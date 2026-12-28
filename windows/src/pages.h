#pragma once

#include "page.h"
#include "settings_model.h"

#include <set>
#include <vector>

namespace vkey {

class GeneralPage : public Page {
 public:
  using Page::Page;
  void refresh() override;

 private:
  int template_id() const override;
  void init() override;
  void on_command(int id, int code) override;
  void on_draw(const DRAWITEMSTRUCT &item) override;
  void show_settings();
  void show_spelling();
  void show_presets();
  void show_example();
  void choose_method(int id);
  void set_start_at_login();
  void choose_preset(size_t index);
  void customise_icon();
};

class AppsPage : public Page {
 public:
  using Page::Page;
  void refresh() override;
  void confirm() override;

 private:
  int template_id() const override;
  void init() override;
  void on_command(int id, int code) override;
  void on_notify(const NMHDR &header) override;
  void show_selection();
  void show_more_button(size_t hidden);
  void add_app();
  void remove_app();
  void change_language();
  void open_options();

  std::vector<AppRule> apps_;  // the rows of the list
  std::set<std::string> kept_;  // listed even when not customised
  std::string selected_;        // empty for none
  bool all_ = false;
};

class MacrosPage : public Page {
 public:
  using Page::Page;
  void refresh() override;
  void confirm() override;

 private:
  int template_id() const override;
  void init() override;
  void on_command(int id, int code) override;
  void on_notify(const NMHDR &header) override;
  void show_selection();
  void open_editor(const Macro &macro);
  void edit_selected();
  void delete_selected();

  std::vector<Macro> macros_;  // the rows of the list
  std::string selected_;       // empty for none
};

class AdvancedPage : public Page {
 public:
  using Page::Page;
  void refresh() override;

 private:
  int template_id() const override;
  void init() override;
  void on_command(int id, int code) override;
  void show_settings();
  void show_log_button();
  void show_log();
  void import_all();
};

}  // namespace vkey
