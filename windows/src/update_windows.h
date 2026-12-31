// HTTPS, the signature and SHA-256, all from Windows.
#pragma once

#include "update_flow.h"

namespace vkey {

// Whether this build holds the certificate releases are signed with. Without it nothing is looked
// for.
bool can_update();
UpdatePorts windows_update_ports();

}  // namespace vkey
