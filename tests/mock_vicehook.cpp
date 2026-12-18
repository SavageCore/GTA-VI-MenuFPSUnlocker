#include <Windows.h>

// Test-only loader API. Consume the callback on unload and reject duplicates.
namespace {
HMODULE registeredModule;
void (*callback)();
bool duplicate;
}

extern "C" __declspec(dllexport) void unloadHandlerRegister(HMODULE module, void (*handler)()) {
    if (callback) duplicate = true;
    callback = handler;
    registeredModule = module;
}

extern "C" __declspec(dllexport) bool testUnload(HMODULE module) {
    if (duplicate || !callback || registeredModule != module) return false;
    auto handler = callback;
    callback = nullptr;
    handler();
    return true;
}
