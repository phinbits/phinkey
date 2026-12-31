#include "check.h"

void edit_plan_tests();
void key_router_tests();
void menu_tests();
void settings_tests();
void shortcut_key_tests();
void update_tests();

int main() {
  edit_plan_tests();
  key_router_tests();
  menu_tests();
  settings_tests();
  shortcut_key_tests();
  update_tests();
  if (failures == 0) std::cout << "windows: all checks passed\n";
  return failures == 0 ? 0 : 1;
}
