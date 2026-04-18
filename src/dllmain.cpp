#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

void Hook_Init();
void Hook_Shutdown();

// ─────────────────────────────────────────────────────────────────────────────
// We output as dinput8.dll.
// Elden Ring loads dinput8.dll on startup — if it's present in the game
// directory it gets loaded automatically, no Mod Engine 2 required.
//
// But we also forward the real dinput8 exports so nothing breaks.
// ─────────────────────────────────────────────────────────────────────────────

static HMODULE g_realDInput8 = nullptr;

// Forward the one export the game actually calls
extern "C" __declspec(dllexport)
HRESULT DirectInput8Create(HINSTANCE hinst, DWORD ver, REFIID riid,
                            LPVOID* out, LPUNKNOWN outer) {
    if (!g_realDInput8) return E_FAIL;
    using Fn = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);
    auto fn = reinterpret_cast<Fn>(GetProcAddress(g_realDInput8, "DirectInput8Create"));
    if (!fn) return E_FAIL;
    return fn(hinst, ver, riid, out, outer);
}

// ─────────────────────────────────────────────────────────────────────────────
static DWORD WINAPI MainThread(LPVOID) {
    Hook_Init();
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE hDll, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hDll);

        // Load real dinput8 from System32 so we don't break anything
        wchar_t sysPath[MAX_PATH];
        GetSystemDirectoryW(sysPath, MAX_PATH);
        wcscat_s(sysPath, L"\\dinput8.dll");
        g_realDInput8 = LoadLibraryW(sysPath);

        // Initialize mod on a separate thread to avoid loader lock
        CreateThread(nullptr, 0, MainThread, nullptr, 0, nullptr);
    }
    else if (reason == DLL_PROCESS_DETACH) {
        Hook_Shutdown();
        if (g_realDInput8) FreeLibrary(g_realDInput8);
    }
    return TRUE;
}
