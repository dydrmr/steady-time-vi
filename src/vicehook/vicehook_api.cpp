// SPDX-License-Identifier: GPL-3.0-or-later
#include "vicehook_api.h"

namespace steadytime {

ViceHookApi vh;

bool ViceHookApi::load() {
    module = GetModuleHandleW(L"ViceHook.dll");
    if (!module) return false;
#define X(name) name = reinterpret_cast<decltype(name)>(reinterpret_cast<void*>(GetProcAddress(module, #name)));
    STEADYTIME_EXPORTS(X)
    STEADYTIME_NEWER_EXPORTS(X)
#undef X
#define X(name) if (!name) return false;
    STEADYTIME_EXPORTS(X)
#undef X
    return true;
}

bool ViceHookApi::recentEnough() const {
#define X(name) if (!name) return false;
    STEADYTIME_NEWER_EXPORTS(X)
#undef X
    return true;
}

}  // namespace steadytime
