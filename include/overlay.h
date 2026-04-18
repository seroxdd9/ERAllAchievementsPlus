#pragma once
#include "achievements.h"
#include "save_reader.h"
#include <d3d12.h>
#include <dxgi1_4.h>
#include <vector>
#include <string>

// ─────────────────────────────────────────────────────────────────────────────
// Overlay — owns the ImGui DX12 context + all state
// ─────────────────────────────────────────────────────────────────────────────
class Overlay {
public:
    static Overlay& Get();

    // Called once when the DX12 swapchain is first seen
    bool Init(ID3D12Device* device, DXGI_SWAP_CHAIN_DESC1 desc, HWND hwnd);

    // Called every Present() — draws ImGui if visible
    void Render(IDXGISwapChain3* swapchain);

    // Toggle achievement screen (bound to hotkey)
    void ToggleScreen();

    // Push a popup notification (non-blocking, queued)
    void PushNotification(const Achievement& ach);

    // Called from save-poll thread when a new achievement is detected
    void OnAchievementUnlocked(const Achievement& ach);

    // Access achievements (for condition editor)
    std::vector<Achievement>& Achievements() { return m_achs; }
    SaveReader&                Save()         { return m_save; }

    bool IsVisible() const { return m_screenVisible; }

private:
    Overlay() = default;

    void DrawScreen();
    void DrawNotifications();
    void DrawDiffTool();
    void ApplySteamStyle();

    void SaveState();
    void LoadState();
    bool CheckConditions(const Achievement& ach);

    // DX12 resources
    ID3D12Device*               m_device    = nullptr;
    ID3D12DescriptorHeap*       m_srvHeap   = nullptr;
    ID3D12DescriptorHeap*       m_rtvHeap   = nullptr;
    ID3D12GraphicsCommandList*  m_cmdList   = nullptr;
    ID3D12CommandAllocator*     m_cmdAlloc  = nullptr;
    ID3D12CommandQueue*         m_cmdQueue  = nullptr;
    std::vector<ID3D12Resource*>m_renderTargets;
    UINT                        m_bufferCount = 0;
    bool                        m_initialized = false;

    // State
    bool m_screenVisible  = false;
    int  m_activeTab      = 0; // 0=achievements 1=diff 2=settings
    std::vector<Achievement> m_achs;
    SaveReader               m_save;

    // Diff tool
    std::vector<uint8_t>     m_snapshot;
    bool                     m_hasSnapshot = false;

    struct DiffEntry { uint32_t offset; uint8_t before, after; };
    std::vector<DiffEntry>   m_diffResult;

    // Notification queue
    struct Notif {
        std::string name, desc, icon;
        float       timeLeft = 5.0f;
        bool        entering = true;
        float       slideX   = 380.0f; // starts off-screen
    };
    std::vector<Notif> m_notifQueue;

    HWND  m_hwnd = nullptr;
    float m_dpiScale = 1.0f;

    // Config
    int   m_hotkey        = VK_F9;
    bool  m_soundEnabled  = true;
    float m_notifDuration = 6.0f;

    std::wstring m_savePath;
    std::string  m_stateFile = "er_achievements.json";
};
