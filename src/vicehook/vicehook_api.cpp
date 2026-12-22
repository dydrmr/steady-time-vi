// SPDX-License-Identifier: GPL-3.0-or-later
#include "vicehook_api.h"

namespace slowerdays {

ViceHookApi vh;

bool ViceHookApi::load() {
    module = GetModuleHandleW(L"ViceHook.dll");
    if (!module) return false;
#define X(name) name = reinterpret_cast<decltype(name)>(reinterpret_cast<void*>(GetProcAddress(module, #name)));
    SLOWERDAYS_EXPORTS(X)
    SLOWERDAYS_NEWER_EXPORTS(X)
#undef X
#define X(name) if (!name) return false;
    SLOWERDAYS_EXPORTS(X)
#undef X
    return true;
}

bool ViceHookApi::recentEnough() const {
#define X(name) if (!name) return false;
    SLOWERDAYS_NEWER_EXPORTS(X)
#undef X
    return true;
}

}  // namespace slowerdays
