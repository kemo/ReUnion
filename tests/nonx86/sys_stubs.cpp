// The engine module lookup of interface.cpp for a non-x86 test build (public_amalgamation.cpp is x86 only).
// The fake engine sets the ReHLDS API pointers itself, so the lookup always fails here.
#include "precompiled.h"

CSysModule* Sys_GetModuleHandle(const char* pModuleName) { return nullptr; }
CreateInterfaceFn Sys_GetFactory(CSysModule* pModule) { return nullptr; }
