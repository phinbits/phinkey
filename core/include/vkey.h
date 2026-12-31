// The typing core's C interface.
//
// A handle is not thread-safe: hold one lock around every call. Strings are UTF-8. Free every
// returned char* with vk_free. A returned char* that reports an error is NULL on success.
#ifndef VKEY_H
#define VKEY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct vk_handle vk_handle;

enum { VK_KIND_CHAR = 0, VK_KIND_BACKSPACE = 1, VK_KIND_JUMP = 2 };

// VK_HELD_CMD is Command on macOS and the Windows key on Windows.
enum { VK_HELD_CTRL = 1, VK_HELD_ALT = 2, VK_HELD_SHIFT = 4, VK_HELD_CMD = 8 };

enum { VK_WRITE_BACKSPACE = 0, VK_WRITE_GUARD = 1, VK_WRITE_SELECT = 2 };

typedef struct {
  const uint16_t *text;  // UTF-16, valid until the next vk_key or vk_modifiers
  uint32_t text_len;
  uint32_t backspaces;   // characters to remove before writing text
  bool has_edit;
  bool consumed;         // swallow the key; when false it still goes to the app, after the edit
  bool switched;         // the language changed: redraw the icon
} vk_result;

typedef struct {
  uint32_t method;       // VK_WRITE_*
  uint32_t delay_ms;     // pause between simulated keys, 0 for none
} vk_output_rule;

// Opens the settings file, or starts from the defaults when there is none. If the file can't be
// read it is renamed to "<path>.broken<n>" and *problem says why.
vk_handle *vk_open(const char *path, char **problem);
void vk_close(vk_handle *handle);
void vk_free(char *string);

// Call for every key press the app would get. ch is the Unicode character the key types with only
// Shift and Caps Lock applied ('\r' for Enter, '\t' for Tab, 0x1B for Escape). Arrows, Home, Delete and other keys
// that type nothing are VK_KIND_JUMP.
vk_result vk_key(vk_handle *handle, uint32_t kind, uint32_t ch, uint32_t mods);

// Call on every modifier change: letting go of one may switch the language or change the word.
vk_result vk_modifiers(vk_handle *handle, uint32_t mods);

// The caret may have moved: a mouse click, a paste, waking up.
void vk_jump(vk_handle *handle);

// The app in front changed. Returns true when that changed the language.
bool vk_app(vk_handle *handle, const char *id, bool is_browser);
vk_output_rule vk_output(const vk_handle *handle);

bool vk_vietnamese(const vk_handle *handle);
void vk_set_vietnamese(vk_handle *handle, bool vietnamese);

// Settings are read and written as JSON. A path is a JSON array: ["icon","vietnamese","value"].
// An empty path gets or replaces everything. Setting null removes an app or a macro.
char *vk_get(const vk_handle *handle, const char *path);
char *vk_set(vk_handle *handle, const char *path, const char *value);

// How vk_open found the settings file. Its problem text is why the file couldn't be read, or for
// VK_OPENED_SKIPPED the name of the copy that was kept of it.
#define VK_OPENED_WHOLE 0
#define VK_OPENED_BROKEN 1   // moved aside
#define VK_OPENED_SKIPPED 2  // some settings couldn't be read
#define VK_OPENED_KEPT 3     // no copy could be made, so nothing is written over it
uint32_t vk_opened(const vk_handle *handle);

// Replaces every setting with those of an exported file. A setting or value this version doesn't
// know is left out, and *skipped says so. Returns NULL unless the file is refused.
char *vk_import_settings(vk_handle *handle, const char *json, bool *skipped);

// The menu sign drawn as a keyboard key, for a box of `size` pixels. Points are x and y in turn,
// from the top left. The tile is where the outline starts, then three points for each curve.
typedef struct {
  float tile[98];
  float letter[24];
  uint32_t letter_points;  // 0: write the letter in a font
  float lip;               // the height of the key's side under its face
  uint32_t face_top, face_bottom, side, edge, ink;  // 0xRRGGBB
} vk_key_sign;

// Fills `out` and returns true when an icon's background makes it a key.
bool vk_key_sign_of(const char *background, float size, const char *letter, vk_key_sign *out);

// The PNG of a picture icon, from its value in the settings. Writes it to out, which holds
// VK_PICTURE_MAX bytes, and returns its length, or 0 when the value is no picture we can show.
#define VK_PICTURE_MAX 300000
size_t vk_picture_png(const char *value, uint8_t *out);

// Reads the text of a macro file of PhinKey, EVKey or UniKey. Returns how many macros it held.
uint32_t vk_import_macros(vk_handle *handle, const char *content);

// The macro table as a file to edit by hand: UTF-8 with a BOM and one name = text per line. old is what
// the file holds, len 0 for none: its comments, order and unchanged lines stay. A new file gets header
// as # comments on top.
char *vk_macros_text(const vk_handle *handle, const char *header, const uint8_t *old, size_t len);

// Why a file is refused.
#define VK_MACROS_BLANK 1  // nothing in it, which may be half saved
#define VK_MACROS_NOT_UTF8 2
#define VK_MACROS_NO_EQUALS 3
#define VK_MACROS_NO_NAME 4
#define VK_MACROS_NO_TEXT 5
#define VK_MACROS_SPACE 6  // a space in the name
#define VK_MACROS_TWICE 7
typedef struct {
  uint32_t problem;  // VK_MACROS_*, 0 for none
  uint32_t line;     // 0 for a blank file
  uint32_t first_line;  // of VK_MACROS_TWICE: the line that had the name first
  char *name;           // of VK_MACROS_TWICE, to be freed as other strings, else NULL
} vk_macro_error;

// Replaces the table with what such a file holds, or adds that to it with keep, where the file wins
// for a name in both. When it can't, the table stays and *error says why.
bool vk_load_macros(vk_handle *handle, const uint8_t *content, size_t len, bool keep,
                    vk_macro_error *error);

// Saving takes two steps so that no key waits for the disk: take the text under the lock, then
// write it without the lock. vk_take_unsaved returns NULL when nothing changed since the last call.
char *vk_take_unsaved(vk_handle *handle);
char *vk_write(const char *path, const char *content);

// The list of a release, update.txt. Check its signature before reading it.
enum { VK_UPDATE_BAD = 0, VK_UPDATE_NONE = 1, VK_UPDATE_NEWER = 2 };

typedef struct {
  uint32_t status;   // VK_UPDATE_*; the rest is set for VK_UPDATE_NEWER only
  uint64_t size;     // of the file, in bytes
  char version[32];
  char sha256[65];   // of the file, lower-case hex
} vk_update;

// file is the one this program updates with, running the version it is.
vk_update vk_read_update(const uint8_t *list, size_t len, const char *running, const char *file);

#ifdef __cplusplus
}
#endif

#endif
