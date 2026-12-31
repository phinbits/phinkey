// GDI+, which expects the min and max that NOMINMAX takes away.
#pragma once

#include "win.h"

#include <objidl.h>

#include <algorithm>
namespace Gdiplus {
using std::max;
using std::min;
}  // namespace Gdiplus
#include <gdiplus.h>
