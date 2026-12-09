#pragma once

// Several carrier headers spell the global nullptr_t without including <cstddef> first (MSVC and
// the carrier's own generated TUs get the typedef from other headers). Force the global typedef
// in before anything else so the include order in our generated TU does not matter.
#include <cstddef>

// Endstone 0.11.14 uses std::floorf in level/location.h. The MSVC STL exports it,
// while libstdc++ only guarantees the std::floor overloads. This compatibility
// header is force-included for the Linux shim translation unit only.
#include <cmath>

namespace std
{
using ::floorf;
}
