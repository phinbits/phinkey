// When PhinKeyLite.exe puts a box about the update on screen: one at a time, and none under the
// tray menu.
#pragma once

#include "tray_model.h"

#include <functional>
#include <optional>
#include <utility>

namespace vkey {

class UpdateTeller {
 public:
  struct Ports {
    // What there is to tell now, if anything.
    std::function<std::optional<UpdateBox>()> box;
    // Whether a box has to wait: the tray menu is open, or we are quitting.
    std::function<bool()> blocked;
    // Shows it and waits. Returns whether it was agreed to.
    std::function<bool(const UpdateBox &)> ask;
    std::function<void(UpdateAction)> act;
  };

  explicit UpdateTeller(Ports ports) : ports_(std::move(ports)) {}

  // Something the user chose has an answer. Told now, or as soon as it may be.
  void tell();
  // What blocked a box is gone.
  void resume();

 private:
  void show();

  Ports ports_;
  bool due_ = false;
  bool asking_ = false;  // a box is open
};

}  // namespace vkey
