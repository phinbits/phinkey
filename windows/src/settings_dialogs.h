// The modal dialogs the settings tabs open.
#pragma once

#include "page.h"
#include "settings_model.h"

#include <optional>

namespace vkey {

// The rules of one app, apart from its language.
class AppDialog : public Page {
 public:
  AppDialog(PageContext &context, std::string app) : Page(context), app_(std::move(app)) {}

 private:
  int template_id() const override;
  void init() override;
  void on_command(int id, int code) override;
  void show_rule();
  void change_rule(int id);

  std::string app_;
};

class IconDialog : public Page {
 public:
  using Page::Page;

 private:
  int template_id() const override;
  void init() override;
  void on_command(int id, int code) override;
  void on_draw(const DRAWITEMSTRUCT &item) override;
  void show_style();
  void show_kind();
  void change_field(int id, const char *setting);
  void change_color(int id, const char *setting);
  void pick_color_for(int id);
  void browse();
  void save(const char *setting, const std::string &json);
  void show_problems();

  bool vietnamese_ = true;
};

// Adds a macro, or edits one.
class MacroDialog : public Page {
 public:
  MacroDialog(PageContext &context, Macro original)
      : Page(context), original_(std::move(original)) {}
  // The abbreviation that was saved, if one was.
  const std::optional<std::string> &saved() const { return saved_; }

 private:
  int template_id() const override;
  void init() override;
  void on_command(int id, int code) override;
  void save();
  void refuse(int field, const std::wstring &problem);
  void write(const Macro &macro);

  Macro original_;  // empty for a new macro
  std::optional<std::string> saved_;
};

}  // namespace vkey
