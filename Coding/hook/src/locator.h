#pragma once

#include <windows.h>

#include "profiles.h"

void *LocateHook(HMODULE module, const HookSpec &spec);
