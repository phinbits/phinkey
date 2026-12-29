// The machine around the router: keys go to a fake app, and settings are its own.
#pragma once

#include "check.h"
#include "fake_app.h"
#include "key_router.h"
#include "modifiers.h"
#include "temp_settings.h"

#include <atomic>
#include <chrono>
#include <future>

// Types on US keys. Keys let through reach the app like the ones sent.
class Desk : public vkey::Keyboard {
 public:
  explicit Desk(bool browser = false)
      : core(settings.path, problem),
        queue({[this](auto events) { send(events); }, [this](uint32_t) { pause(); },
               [this] { return window.load(); }}),
        router(core, queue, *this) {
    CHECK(core.set(vkey::json_path({"method"}), "\"vni\"").empty());
    CHECK(core.set(vkey::json_path({"restore_misspelt"}), "false").empty());
    core.app("app.exe", browser);
  }

  vkey::Typed read(const vkey::KeyEvent &key, unsigned held) override {
    const bool shift = !vkey::is_command(held) && (held & vkey::kShifts);
    if (input_method) return {};
    if (key.vk == 0x08) return {VK_KIND_BACKSPACE, 0};
    if (key.vk == 0x1B) return {VK_KIND_CHAR, 0x1B};
    if (key.vk == 0x0D || key.vk == 0x09 || key.vk == 0x20) return {VK_KIND_CHAR, key.vk};
    if (key.vk >= 0x30 && key.vk < 0x3A) return {VK_KIND_CHAR, shift ? uint32_t{'!'} : key.vk};
    if (key.vk < 0x41 || key.vk > 0x5A) return {VK_KIND_JUMP, 0};
    return {VK_KIND_CHAR, key.vk + (shift ? 0u : 32u)};
  }
  unsigned held() const override { return down; }
  uintptr_t front() const override { return window; }
  void language_switched() override { ++switches; }
  void edited(uint32_t, size_t) override { ++edits; }

  bool event(vkey::KeyEvent key) {
    const bool swallowed = router.on_key(key);
    if (!swallowed) send({&key, 1});
    return swallowed;
  }
  void down_key(uint16_t vk) { event({vk, 1}); }
  void up_key(uint16_t vk) { event({vk, 1, false, true}); }
  void type(std::string_view keys) {
    for (const char key : keys) {
      down_key(static_cast<uint16_t>(key));
      up_key(static_cast<uint16_t>(key));
    }
  }

  void send(std::span<const vkey::KeyEvent> events) {
    std::lock_guard lock(mutex);
    for (const vkey::KeyEvent &event : events) {
      sent.push_back(event);
      const unsigned bit = vkey::modifier_bit(event.vk);
      down = event.up ? down & ~bit : down | bit;
    }
    app.receive(events);
  }
  void pause() {
    ++pauses;
    if (gate.valid()) gate.wait();
  }

  // Fails instead of hanging when the queue never empties.
  void finish_writing() {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (queue.busy() && std::chrono::steady_clock::now() < deadline) std::this_thread::yield();
    CHECK(!queue.busy());
  }

  TempSettings settings;
  std::string problem;
  vkey::Core core;
  FakeApp app;
  std::mutex mutex;
  std::vector<vkey::KeyEvent> sent;
  std::atomic<unsigned> down = 0;
  std::atomic<int> pauses = 0;
  std::atomic<uintptr_t> window = 1;
  int switches = 0;
  int edits = 0;
  bool input_method = false;
  std::shared_future<void> gate;
  vkey::OutputQueue queue;
  vkey::KeyRouter router;
};
