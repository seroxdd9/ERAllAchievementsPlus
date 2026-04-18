#include "overlay.h"
#include <MinHook.h>
#include <dxgi1_4.h>
#include <d3d12.h>

// ─────────────────────────────────────────────────────────────────────────────
// We hook IDXGISwapChain::Present by finding the vtable address.
// No external tools needed — we create a dummy swapchain, grab its vtable,
// then destroy it and hook the real thing.
// ─────────────────────────────────────────────────────────────────────────────

using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
static PresentFn g_origPresent = nullptr;

static ID3D12Device*        g_device    = nullptr;
static ID3D12CommandQueue*  g_cmdQueue  = nullptr;
static bool                 g_initDone  = false;

// ── Hooked Present ────────────────────────────────────────────────────────────
static HRESULT STDMETHODCALLTYPE HookedPresent(IDXGISwapChain* sc, UINT sync, UINT flags) {
    IDXGISwapChain3* sc3 = nullptr;
    sc->QueryInterface(IID_PPV_ARGS(&sc3));

    if (sc3 && g_device && !g_initDone) {
        DXGI_SWAP_CHAIN_DESC1 desc{};
        sc3->GetDesc1(&desc);
        HWND hwnd = nullptr;
        sc3->GetHwnd(&hwnd);
        Overlay::Get().Init(g_device, desc, hwnd);
        g_initDone = true;
    }

    if (sc3 && g_initDone) {
        Overlay::Get().Render(sc3);
        sc3->Release();
    }

    return g_origPresent(sc, sync, flags);
}

// ── Command Queue capture (needed before Present hook) ────────────────────────
// We hook ID3D12CommandQueue::ExecuteCommandLists to steal the queue pointer.
using ExecCLsFn = void(STDMETHODCALLTYPE*)(ID3D12CommandQueue*, UINT,
                                            ID3D12CommandList* const*);
static ExecCLsFn g_origExecCLs = nullptr;

static void STDMETHODCALLTYPE HookedExecCLs(ID3D12CommandQueue* q, UINT n,
                                              ID3D12CommandList* const* lists) {
    if (!g_cmdQueue && q) {
        D3D12_COMMAND_QUEUE_DESC qd = q->GetDesc();
        if (qd.Type == D3D12_COMMAND_LIST_TYPE_DIRECT) {
            g_cmdQueue = q;
            // Grab device
            q->GetDevice(IID_PPV_ARGS(&g_device));
        }
    }
    g_origExecCLs(q, n, lists);
}

// ── Hook installation ─────────────────────────────────────────────────────────
static void* GetVTableEntry(void* obj, size_t index) {
    void** vtable = *reinterpret_cast<void***>(obj);
    return vtable[index];
}

static bool InstallHooks() {
    // ── 1. Dummy D3D12 device + command queue to get vtable ──────────────────
    IDXGIFactory4*       factory = nullptr;
    IDXGIAdapter*        adapter = nullptr;
    ID3D12Device*        dev     = nullptr;
    ID3D12CommandQueue*  queue   = nullptr;

    CreateDXGIFactory1(IID_PPV_ARGS(&factory));
    factory->EnumAdapters(0, &adapter);

    D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&dev));

    D3D12_COMMAND_QUEUE_DESC qDesc{};
    qDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    dev->CreateCommandQueue(&qDesc, IID_PPV_ARGS(&queue));

    // Hook ExecuteCommandLists (vtable index 10)
    auto* execTarget = GetVTableEntry(queue, 10);
    MH_CreateHook(execTarget, &HookedExecCLs, reinterpret_cast<void**>(&g_origExecCLs));
    MH_EnableHook(execTarget);

    // ── 2. Dummy swapchain to get Present vtable ──────────────────────────────
    HWND dummyHwnd = CreateWindowExW(0, L"STATIC", L"", WS_OVERLAPPED,
                                     0, 0, 8, 8, nullptr, nullptr,
                                     GetModuleHandleW(nullptr), nullptr);

    IDXGISwapChain1* sc1 = nullptr;
    DXGI_SWAP_CHAIN_DESC1 scDesc{};
    scDesc.BufferCount  = 2;
    scDesc.Format       = DXGI_FORMAT_R8G8B8A8_UNORM;
    scDesc.BufferUsage  = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scDesc.SampleDesc   = {1, 0};
    scDesc.SwapEffect   = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scDesc.Width        = 8;
    scDesc.Height       = 8;

    factory->CreateSwapChainForHwnd(queue, dummyHwnd, &scDesc, nullptr, nullptr, &sc1);

    // Present is vtable index 8
    auto* presentTarget = GetVTableEntry(sc1, 8);
    MH_CreateHook(presentTarget, &HookedPresent, reinterpret_cast<void**>(&g_origPresent));
    MH_EnableHook(presentTarget);

    // Cleanup dummies
    sc1->Release();
    DestroyWindow(dummyHwnd);
    queue->Release();
    dev->Release();
    adapter->Release();
    factory->Release();

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Called from DllMain
// ─────────────────────────────────────────────────────────────────────────────
void Hook_Init() {
    MH_Initialize();
    InstallHooks();
}

void Hook_Shutdown() {
    MH_DisableHook(MH_ALL_HOOKS);
    MH_Uninitialize();
}
