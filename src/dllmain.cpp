#define WIN32_LEAN_AND_MEAN
#include "client/client.hpp"
BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { internal_client::module_handle = instance; DisableThreadLibraryCalls(instance); }
    return TRUE;
}
