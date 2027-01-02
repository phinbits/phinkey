#include "update_teller.h"

namespace vkey {

void UpdateTeller::tell() {
  due_ = true;
  resume();
}

// An open box takes up what is due when it closes.
void UpdateTeller::resume() {
  while (due_ && !asking_ && !ports_.blocked()) show();
}

// What changed under the box is told next, if something is due or the user agreed to what no longer
// holds. The same is not told twice.
void UpdateTeller::show() {
  due_ = false;
  const std::optional<UpdateBox> box = ports_.box();
  if (!box) return;
  asking_ = true;
  const bool agreed = ports_.ask(*box) && box->yes != UpdateAction::None;
  asking_ = false;
  if (ports_.box() != box) {
    due_ = due_ || agreed;
    return;
  }
  due_ = false;
  if (agreed) ports_.act(box->yes);
}

}  // namespace vkey
