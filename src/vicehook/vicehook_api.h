// ViceHook's exports, looked up by name, so no import library is needed and an old ViceHook gives a clear message.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "main.h"  // ViceHook's SDK (MIT)

namespace steadytime {

#define STEADYTIME_EXPORTS(X) \
    X(scriptRegister) X(scriptUnregister) X(scriptWait) \
    X(nativeInit) X(nativeCall) \
    \
    X(drawRect) X(drawText) X(showNotification) X(logLine) \
    X(getGameVersion) X(getGameBase)

// Missing before ViceHook 0.12.0.
#define STEADYTIME_NEWER_EXPORTS(X) \
    X(nativeExists) X(unloadHandlerRegister) X(getTextWidth) X(drawLine) X(memRead) X(memWrite) X(menuPageAdd) X(menuItemAdd)

struct ViceHookApi {
#define X(name) decltype(&::name) name = nullptr;
    STEADYTIME_EXPORTS(X)
    STEADYTIME_NEWER_EXPORTS(X)
#undef X
    HMODULE module = nullptr;

    bool load();              // false: no usable ViceHook
    bool recentEnough() const;  // 0.12.0 or newer
};

extern ViceHookApi vh;

}  // namespace steadytime
