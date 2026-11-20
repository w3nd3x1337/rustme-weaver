#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

struct HandleCloser { void operator()(void* value) const { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); } };
using Handle = std::unique_ptr<void, HandleCloser>;

std::runtime_error failure(const char* operation) { return std::runtime_error(std::string(operation) + ": Windows error " + std::to_string(GetLastError())); }

MODULEENTRY32W find_module(DWORD pid, const std::wstring& name, bool full_path = false) {
    for (unsigned attempt = 0; attempt < 10; ++attempt) {
        Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid));
        if (snapshot.get() == INVALID_HANDLE_VALUE) { if (GetLastError() == ERROR_BAD_LENGTH) { Sleep(20); continue; } throw failure("CreateToolhelp32Snapshot"); }
        MODULEENTRY32W entry{}; entry.dwSize = sizeof(entry);
        if (!Module32FirstW(snapshot.get(), &entry)) throw failure("Module32FirstW");
        do { if (_wcsicmp(full_path ? entry.szExePath : entry.szModule, name.c_str()) == 0) return entry; } while (Module32NextW(snapshot.get(), &entry));
        return {};
    }
    throw std::runtime_error("module snapshot did not stabilize");
}

DWORD remote_call(HANDLE process, uintptr_t function, void* argument) {
    Handle thread(CreateRemoteThread(process, nullptr, 0, reinterpret_cast<LPTHREAD_START_ROUTINE>(function), argument, 0, nullptr));
    if (!thread) throw failure("CreateRemoteThread");
    DWORD wait = WaitForSingleObject(thread.get(), 15000);
    if (wait == WAIT_TIMEOUT) throw std::runtime_error("remote call timed out; no retry performed");
    if (wait != WAIT_OBJECT_0) throw failure("WaitForSingleObject");
    DWORD code{};
    if (!GetExitCodeThread(thread.get(), &code)) throw failure("GetExitCodeThread");
    return code;
}

uintptr_t remote_system_function(DWORD pid, const char* name) {
    FARPROC function = GetProcAddress(GetModuleHandleW(L"kernel32.dll"), name);
    if (!function) throw failure("GetProcAddress");
    HMODULE owner{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(function), &owner)) throw failure("GetModuleHandleExW");
    wchar_t path[32768]{};
    if (!GetModuleFileNameW(owner, path, static_cast<DWORD>(std::size(path)))) throw failure("GetModuleFileNameW");
    auto remote = find_module(pid, std::filesystem::path(path).filename().wstring());
    if (!remote.modBaseAddr) throw std::runtime_error("system module absent in target");
    uintptr_t offset = reinterpret_cast<uintptr_t>(function) - reinterpret_cast<uintptr_t>(owner);
    if (offset >= remote.modBaseSize) throw std::runtime_error("system function RVA out of range");
    return reinterpret_cast<uintptr_t>(remote.modBaseAddr) + offset;
}

int wmain(int argc, wchar_t** argv) {
    try {
        if (argc < 3 || argc > 4) throw std::runtime_error("usage: Loader.exe PID DLL [stop]");
        DWORD pid = std::stoul(argv[1]);
        std::wstring dll = std::filesystem::canonical(argv[2]).wstring();
        Handle process(OpenProcess(PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, pid));
        if (!process) throw failure("OpenProcess");
        wchar_t process_path[32768]{}; DWORD process_path_size = static_cast<DWORD>(std::size(process_path));
        if (!QueryFullProcessImageNameW(process.get(), 0, process_path, &process_path_size)) throw failure("QueryFullProcessImageNameW");
        if (_wcsicmp(std::filesystem::path(process_path).filename().c_str(), L"rustme.exe") != 0) throw std::runtime_error("target is not rustme.exe");
        auto loaded = find_module(pid, dll, true);
        bool stop = argc == 4 && _wcsicmp(argv[3], L"stop") == 0;
        if (!loaded.modBaseAddr && stop) throw std::runtime_error("internal DLL is not loaded");
        if (!loaded.modBaseAddr) {
            SIZE_T bytes = (dll.size() + 1) * sizeof(wchar_t);
            void* remote_path = VirtualAllocEx(process.get(), nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
            if (!remote_path) throw failure("VirtualAllocEx");
            bool thread_completed = false;
            try {
                SIZE_T written{};
                if (!WriteProcessMemory(process.get(), remote_path, dll.c_str(), bytes, &written) || written != bytes) throw failure("WriteProcessMemory");
                remote_call(process.get(), remote_system_function(pid, "LoadLibraryW"), remote_path);
                thread_completed = true;
            } catch (...) {
                if (thread_completed) VirtualFreeEx(process.get(), remote_path, 0, MEM_RELEASE);
                throw;
            }
            VirtualFreeEx(process.get(), remote_path, 0, MEM_RELEASE);
            loaded = find_module(pid, dll, true);
            if (!loaded.modBaseAddr) throw std::runtime_error("LoadLibraryW completed, but DLL is absent from module list");
        }
        HMODULE local = LoadLibraryExW(dll.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
        if (!local) throw failure("LoadLibraryExW");
        FARPROC entry = GetProcAddress(local, stop ? "Stop" : "Start");
        if (!entry) { FreeLibrary(local); throw std::runtime_error("DLL export missing"); }
        uintptr_t rva = reinterpret_cast<uintptr_t>(entry) - reinterpret_cast<uintptr_t>(local);
        FreeLibrary(local);
        if (rva >= loaded.modBaseSize) throw std::runtime_error("DLL export RVA out of range");
        DWORD result = remote_call(process.get(), reinterpret_cast<uintptr_t>(loaded.modBaseAddr) + rva, nullptr);
        if (result != 1 && result != 2) throw std::runtime_error("DLL entry rejected startup");
        std::cout << (stop ? "Stop requested" : "DLL loaded; Start accepted") << std::endl;
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << std::endl; return 1; }
}
