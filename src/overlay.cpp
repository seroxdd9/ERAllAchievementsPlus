#include "overlay.h"
#include "imgui.h"
#include "imgui_impl_dx12.h"
#include "imgui_impl_win32.h"
#include <fstream>
#include <nlohmann/json.hpp> // header-only, place in vendor/

using json = nlohmann::json;

// ─────────────────────────────────────────────────────────────────────────────
// Colors (Elden Ring theme)
// ─────────────────────────────────────────────────────────────────────────────
namespace C {
    inline ImVec4 Gold    = {0.788f, 0.659f, 0.298f, 1.f};
    inline ImVec4 GoldDim = {0.545f, 0.412f, 0.078f, 1.f};
    inline ImVec4 BgDark  = {0.039f, 0.031f, 0.024f, 0.97f};
    inline ImVec4 BgPanel = {0.078f, 0.063f, 0.039f, 0.95f};
    inline ImVec4 TextLt  = {0.910f, 0.835f, 0.627f, 1.f};
    inline ImVec4 TextMid = {0.478f, 0.420f, 0.314f, 1.f};
    inline ImVec4 TextDim = {0.239f, 0.204f, 0.145f, 1.f};
    inline ImVec4 Border  = {0.165f, 0.125f, 0.063f, 1.f};
    inline ImVec4 AccentG = {0.290f, 0.490f, 0.247f, 1.f}; // green badge
    inline ImVec4 Transpt = {0.f,    0.f,    0.f,    0.f};
}

// ─────────────────────────────────────────────────────────────────────────────
Overlay& Overlay::Get() {
    static Overlay inst;
    return inst;
}

// ─────────────────────────────────────────────────────────────────────────────
bool Overlay::Init(ID3D12Device* device, DXGI_SWAP_CHAIN_DESC1 desc, HWND hwnd) {
    if (m_initialized) return true;
    m_device = device;
    m_hwnd   = hwnd;
    m_bufferCount = desc.BufferCount;

    // SRV heap (ImGui uses 1 descriptor for its font texture)
    D3D12_DESCRIPTOR_HEAP_DESC srvDesc{};
    srvDesc.Type           = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    srvDesc.NumDescriptors = 1;
    srvDesc.Flags          = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    device->CreateDescriptorHeap(&srvDesc, IID_PPV_ARGS(&m_srvHeap));

    // RTV heap
    D3D12_DESCRIPTOR_HEAP_DESC rtvDesc{};
    rtvDesc.Type           = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    rtvDesc.NumDescriptors = m_bufferCount;
    device->CreateDescriptorHeap(&rtvDesc, IID_PPV_ARGS(&m_rtvHeap));

    // Command infrastructure
    device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_cmdAlloc));
    device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT,
        m_cmdAlloc, nullptr, IID_PPV_ARGS(&m_cmdList));
    m_cmdList->Close();

    // ImGui setup
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr; // don't write imgui.ini
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX12_Init(device, m_bufferCount,
        DXGI_FORMAT_R8G8B8A8_UNORM,
        m_srvHeap,
        m_srvHeap->GetCPUDescriptorHandleForHeapStart(),
        m_srvHeap->GetGPUDescriptorHandleForHeapStart());

    ApplySteamStyle();

    // Load achievements + state
    m_achs = BuildAchievementList();
    LoadState();

    // Find & load save file
    auto savePath = SaveReader::FindSavePath();
    if (!savePath.empty()) m_save.Load(savePath);

    m_initialized = true;
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
void Overlay::ApplySteamStyle() {
    auto& s = ImGui::GetStyle();
    s.WindowRounding   = 0.f;
    s.FrameRounding    = 0.f;
    s.PopupRounding    = 0.f;
    s.ScrollbarRounding= 0.f;
    s.GrabRounding     = 0.f;
    s.TabRounding      = 0.f;
    s.WindowBorderSize = 1.f;
    s.FrameBorderSize  = 0.f;
    s.ItemSpacing      = {8.f, 6.f};
    s.FramePadding     = {8.f, 6.f};
    s.WindowPadding    = {14.f, 14.f};

    auto* col = s.Colors;
    col[ImGuiCol_WindowBg]          = C::BgDark;
    col[ImGuiCol_ChildBg]           = C::BgPanel;
    col[ImGuiCol_Border]            = C::Border;
    col[ImGuiCol_Text]              = C::TextLt;
    col[ImGuiCol_TextDisabled]      = C::TextDim;
    col[ImGuiCol_Header]            = {C::Gold.x,C::Gold.y,C::Gold.z,0.15f};
    col[ImGuiCol_HeaderHovered]     = {C::Gold.x,C::Gold.y,C::Gold.z,0.25f};
    col[ImGuiCol_HeaderActive]      = {C::Gold.x,C::Gold.y,C::Gold.z,0.35f};
    col[ImGuiCol_Button]            = {C::GoldDim.x,C::GoldDim.y,C::GoldDim.z,0.3f};
    col[ImGuiCol_ButtonHovered]     = {C::Gold.x,C::Gold.y,C::Gold.z,0.4f};
    col[ImGuiCol_ButtonActive]      = {C::Gold.x,C::Gold.y,C::Gold.z,0.6f};
    col[ImGuiCol_Tab]               = {0.f,0.f,0.f,0.f};
    col[ImGuiCol_TabHovered]        = {C::Gold.x,C::Gold.y,C::Gold.z,0.2f};
    col[ImGuiCol_TabActive]         = {C::GoldDim.x,C::GoldDim.y,C::GoldDim.z,0.5f};
    col[ImGuiCol_TitleBg]           = C::BgDark;
    col[ImGuiCol_TitleBgActive]     = C::BgDark;
    col[ImGuiCol_FrameBg]           = {0.06f,0.05f,0.03f,0.8f};
    col[ImGuiCol_FrameBgHovered]    = {0.10f,0.08f,0.05f,0.8f};
    col[ImGuiCol_ScrollbarBg]       = C::Transpt;
    col[ImGuiCol_ScrollbarGrab]     = C::Border;
    col[ImGuiCol_ScrollbarGrabHovered] = C::GoldDim;
    col[ImGuiCol_Separator]         = C::Border;
    col[ImGuiCol_CheckMark]         = C::Gold;
    col[ImGuiCol_SliderGrab]        = C::Gold;
    col[ImGuiCol_SliderGrabActive]  = C::TextLt;
}

// ─────────────────────────────────────────────────────────────────────────────
void Overlay::Render(IDXGISwapChain3* swapchain) {
    if (!m_initialized) return;

    // Poll hotkey
    static bool wasDown = false;
    bool isDown = (GetAsyncKeyState(m_hotkey) & 0x8000) != 0;
    if (isDown && !wasDown) ToggleScreen();
    wasDown = isDown;

    // Poll save file every ~10 seconds
    static DWORD lastSavePoll = 0;
    DWORD now = GetTickCount();
    if (now - lastSavePoll > 10000) {
        lastSavePoll = now;
        if (m_save.HasChanged()) {
            m_save.Reload();
            // Re-check all conditions
            for (auto& ach : m_achs) {
                if (!ach.unlocked && !ach.conditions.empty() && CheckConditions(ach)) {
                    ach.unlocked = true;
                    PushNotification(ach);
                    SaveState();
                }
            }
        }
    }

    // Update notifications (animate)
    float dt = ImGui::GetIO().DeltaTime;
    for (auto& n : m_notifQueue) {
        if (n.entering) {
            n.slideX = max(0.f, n.slideX - dt * 900.f);
            if (n.slideX <= 0.f) n.entering = false;
        } else {
            n.timeLeft -= dt;
        }
    }
    // Remove expired
    m_notifQueue.erase(
        std::remove_if(m_notifQueue.begin(), m_notifQueue.end(),
            [](const Notif& n){ return !n.entering && n.timeLeft <= 0.f; }),
        m_notifQueue.end());

    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    if (m_screenVisible) DrawScreen();
    DrawNotifications();

    ImGui::Render();
    // (Command list submission handled by hook — see hook_d3d12.cpp)
}

// ─────────────────────────────────────────────────────────────────────────────
void Overlay::DrawScreen() {
    const ImGuiIO& io = ImGui::GetIO();
    ImVec2 displaySize = io.DisplaySize;

    // Center window
    float W = 760.f * m_dpiScale;
    float H = 560.f * m_dpiScale;
    ImGui::SetNextWindowPos({(displaySize.x-W)*0.5f, (displaySize.y-H)*0.5f},
                            ImGuiCond_Once);
    ImGui::SetNextWindowSize({W, H}, ImGuiCond_Once);
    ImGui::SetNextWindowBgAlpha(0.97f);

    ImGuiWindowFlags wf = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar;
    if (!ImGui::Begin("⚔  ELDEN RING — Achievements", &m_screenVisible, wf)) {
        ImGui::End(); return;
    }

    // Character info bar
    if (m_save.Path().empty()) {
        ImGui::TextColored(C::GoldDim, "⚠  Save file not found. Place mod in game folder.");
    } else {
        auto& slots = m_save.Slots();
        int   active = m_save.ActiveSlot();
        ImGui::TextColored(C::GoldDim, "Save file: ");
        ImGui::SameLine();
        ImGui::TextColored(C::TextMid, "%ls", m_save.Path().filename().c_str());
        ImGui::SameLine(0, 20.f);
        // Slot selector
        ImGui::TextColored(C::GoldDim, "Character: ");
        ImGui::SameLine();
        std::vector<std::string> names;
        for (auto& s : slots)
            names.push_back(s.valid
                ? (s.charName + " (Lv " + std::to_string(s.level) + ")" +
                   (s.index == active ? " ◄" : ""))
                : "[Empty]");
        static int selected = -1;
        if (selected < 0) selected = active;
        ImGui::SetNextItemWidth(200.f);
        if (ImGui::BeginCombo("##slot", names[selected].c_str())) {
            for (int i = 0; i < (int)names.size(); ++i) {
                if (!slots[i].valid) continue;
                if (ImGui::Selectable(names[i].c_str(), selected == i))
                    selected = i;
            }
            ImGui::EndCombo();
        }
    }

    ImGui::Separator();

    // Tabs
    if (ImGui::BeginTabBar("##tabs")) {
        if (ImGui::BeginTabItem("Achievements")) {
            DrawAchievementsTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Diff Tool")) {
            DrawDiffTool();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Settings")) {
            DrawSettings();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::End();
}

// ─────────────────────────────────────────────────────────────────────────────
void Overlay::DrawAchievementsTab() {
    int done  = 0;
    int total = (int)m_achs.size();
    for (auto& a : m_achs) if (a.unlocked) done++;

    // Progress bar
    ImGui::ProgressBar((float)done/total, {-1,6}, "");
    ImGui::SameLine(-1);
    ImGui::TextColored(C::GoldDim, "%d / %d", done, total);
    ImGui::Spacing();

    // Per-category sections
    const char* cats[] = {"Collector","Explorer","Challenge","Completionist","Meme"};
    for (const char* cat : cats) {
        bool anyInCat = false;
        for (auto& a : m_achs) if (a.category == cat) { anyInCat = true; break; }
        if (!anyInCat) continue;

        ImGui::PushStyleColor(ImGuiCol_Text, C::GoldDim);
        bool open = ImGui::CollapsingHeader(cat, ImGuiTreeNodeFlags_DefaultOpen);
        ImGui::PopStyleColor();
        if (!open) continue;

        for (auto& ach : m_achs) {
            if (ach.category != cat) continue;

            bool isDone = ach.unlocked;

            // Row background highlight if done
            if (isDone) ImGui::PushStyleColor(ImGuiCol_ChildBg, {C::Gold.x,C::Gold.y,C::Gold.z,0.05f});

            ImGui::BeginGroup();

            // Left accent bar
            ImVec2 rowMin = ImGui::GetCursorScreenPos();
            float  rowH   = 52.f;
            ImGui::GetWindowDrawList()->AddRectFilled(
                rowMin,
                {rowMin.x + 3.f, rowMin.y + rowH},
                isDone ? IM_COL32(201,168,76,200) : IM_COL32(42,32,16,200));

            ImGui::SetCursorScreenPos({rowMin.x + 8.f, rowMin.y + 4.f});

            // Icon
            ImGui::Text("%s", ach.icon.c_str());
            ImGui::SameLine();

            // Name + desc
            ImGui::BeginGroup();
            ImGui::TextColored(isDone ? C::TextLt : C::TextDim, "%s", ach.name.c_str());
            ImGui::PushStyleColor(ImGuiCol_Text, C::TextMid);
            ImGui::TextWrapped("%s", ach.desc.c_str());
            ImGui::PopStyleColor();

            // Condition tags
            auto& conds = ach.conditions;
            if (!conds.empty()) {
                int metCount = 0;
                const uint8_t* slotData = m_save.SlotData(m_save.ActiveSlot());
                for (auto& c : conds) {
                    bool met = false;
                    if (slotData) {
                        if (c.type == CondType::Bit)
                            met = ((slotData[c.offset] >> c.bit) & 1) == 1;
                        else if (c.type == CondType::Byte)
                            met = slotData[c.offset] == c.value;
                    }
                    if (met) metCount++;
                    ImVec4 tc = met ? C::Gold : C::TextDim;
                    ImGui::PushStyleColor(ImGuiCol_Text, tc);
                    ImGui::SmallButton(c.label.c_str());
                    ImGui::PopStyleColor();
                    ImGui::SameLine();
                }
                ImGui::TextColored(C::GoldDim, "%d/%d", metCount, (int)conds.size());
            }
            ImGui::EndGroup();

            ImGui::SameLine(ImGui::GetContentRegionAvail().x - 90.f);

            if (isDone) {
                ImGui::TextColored(C::Gold, "✓ Done");
            } else {
                if (ImGui::Button(("Fire##" + ach.id).c_str(), {60,24})) {
                    ach.unlocked = true;
                    PushNotification(ach);
                    SaveState();
                }
            }

            ImGui::EndGroup();
            if (isDone) ImGui::PopStyleColor();

            ImGui::GetWindowDrawList()->AddLine(
                {rowMin.x, rowMin.y + rowH},
                {rowMin.x + ImGui::GetContentRegionAvail().x, rowMin.y + rowH},
                IM_COL32(42,32,16,200));
            ImGui::Dummy({0, 8});
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
void Overlay::DrawDiffTool() {
    ImGui::TextColored(C::GoldDim, "How to find offsets:");
    ImGui::TextColored(C::TextMid,
        "1. Take Snapshot\n"
        "2. Collect an item in-game (wait for auto-save)\n"
        "3. Click Find Changes\n"
        "4. Click [+] next to changed byte → assign to achievement");
    ImGui::Spacing();

    const uint8_t* slotData = m_save.SlotData(m_save.ActiveSlot());
    bool hasSave = slotData != nullptr;

    if (ImGui::Button("📷 Snapshot", {120,28})) {
        if (hasSave) {
            m_snapshot.assign(slotData, slotData + m_save.SlotDataSize());
            m_hasSnapshot = true;
            m_diffResult.clear();
        }
    }
    ImGui::SameLine();
    if (!hasSave) ImGui::BeginDisabled();
    if (ImGui::Button("🔍 Find Changes", {140,28}) && m_hasSnapshot) {
        m_diffResult.clear();
        size_t len = min(m_snapshot.size(), m_save.SlotDataSize());
        for (size_t i = 0; i < len && m_diffResult.size() < 500; i++) {
            if (m_snapshot[i] != slotData[i])
                m_diffResult.push_back({(uint32_t)i, m_snapshot[i], slotData[i]});
        }
    }
    if (!hasSave) ImGui::EndDisabled();

    if (m_hasSnapshot) {
        ImGui::SameLine();
        ImGui::TextColored(C::GoldDim, "Snapshot taken (%zu bytes)", m_snapshot.size());
    }

    ImGui::Spacing();

    if (m_diffResult.empty()) {
        if (m_hasSnapshot)
            ImGui::TextColored(C::TextDim, "No changes found yet.");
        return;
    }

    ImGui::TextColored(C::Gold, "%zu byte(s) changed:", m_diffResult.size());
    ImGui::Spacing();

    if (ImGui::BeginTable("##diff", 5,
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
        ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingFixedFit,
        {0, 300}))
    {
        ImGui::TableSetupColumn("Offset",  ImGuiTableColumnFlags_WidthFixed, 90);
        ImGui::TableSetupColumn("Before",  ImGuiTableColumnFlags_WidthFixed, 60);
        ImGui::TableSetupColumn("After",   ImGuiTableColumnFlags_WidthFixed, 60);
        ImGui::TableSetupColumn("Bits 76543210", ImGuiTableColumnFlags_WidthFixed, 130);
        ImGui::TableSetupColumn("Add",     ImGuiTableColumnFlags_WidthFixed, 50);
        ImGui::TableHeadersRow();

        for (auto& d : m_diffResult) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(C::GoldDim, "%08X", d.offset);

            ImGui::TableSetColumnIndex(1);
            ImGui::TextColored({0.7f,0.3f,0.3f,1.f}, "%02X", d.before);

            ImGui::TableSetColumnIndex(2);
            ImGui::TextColored({0.3f,0.7f,0.4f,1.f}, "%02X", d.after);

            ImGui::TableSetColumnIndex(3);
            // Show which bits changed
            for (int b = 7; b >= 0; b--) {
                bool wasBit = (d.before >> b) & 1;
                bool nowBit = (d.after  >> b) & 1;
                bool changed = wasBit != nowBit;
                ImVec4 c = changed
                    ? (nowBit ? C::Gold : ImVec4{0.7f,0.3f,0.3f,1.f})
                    : C::TextDim;
                ImGui::TextColored(c, "%d", nowBit);
                if (b > 0) ImGui::SameLine(0, 2);
            }

            ImGui::TableSetColumnIndex(4);
            if (ImGui::SmallButton(("+ ##" + std::to_string(d.offset)).c_str())) {
                // Open a small popup to assign this offset+bit to an achievement
                ImGui::OpenPopup(("add_cond##" + std::to_string(d.offset)).c_str());
            }

            // Assignment popup
            if (ImGui::BeginPopup(("add_cond##" + std::to_string(d.offset)).c_str())) {
                ImGui::TextColored(C::Gold, "Assign offset %08X", d.offset);
                ImGui::Separator();

                static int achIdx = 0;
                static int bitIdx = 0;
                static char label[64] = "";

                // Figure out which bit changed
                uint8_t diff = d.before ^ d.after;
                bitIdx = 0;
                for (int b = 0; b < 8; b++) if ((diff >> b) & 1) { bitIdx = b; break; }

                ImGui::Text("Achievement:");
                ImGui::SetNextItemWidth(220);
                if (ImGui::BeginCombo("##ach", m_achs[achIdx].name.c_str())) {
                    for (int i = 0; i < (int)m_achs.size(); i++)
                        if (ImGui::Selectable(m_achs[i].name.c_str(), achIdx == i))
                            achIdx = i;
                    ImGui::EndCombo();
                }
                ImGui::Text("Bit: %d  (auto-detected from diff)", bitIdx);
                ImGui::Text("Label:");
                ImGui::SetNextItemWidth(220);
                ImGui::InputText("##label", label, sizeof(label));

                if (ImGui::Button("Add Condition", {110,24})) {
                    std::string lbl = label[0] ? label
                        : "offset:" + std::to_string(d.offset) + " bit:" + std::to_string(bitIdx);
                    m_achs[achIdx].conditions.push_back(
                        Condition{CondType::Bit, d.offset, (uint8_t)bitIdx, 0, 0, 0, lbl});
                    SaveState();
                    label[0] = 0;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel", {80,24})) ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
        }
        ImGui::EndTable();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
void Overlay::DrawSettings() {
    ImGui::TextColored(C::GoldDim, "HOTKEY");
    ImGui::TextColored(C::TextMid, "Current: F%d", m_hotkey - VK_F1 + 1);
    ImGui::SetNextItemWidth(140);
    static const char* fkeys[] = {"F1","F2","F3","F4","F5","F6","F7","F8","F9","F10","F11","F12"};
    int fIdx = m_hotkey - VK_F1;
    if (ImGui::Combo("Hotkey##hk", &fIdx, fkeys, 12)) {
        m_hotkey = VK_F1 + fIdx;
        SaveState();
    }
    ImGui::Spacing();
    ImGui::Checkbox("Sound effects", &m_soundEnabled);
    ImGui::Spacing();
    ImGui::TextColored(C::GoldDim, "NOTIFICATION DURATION");
    ImGui::SetNextItemWidth(200);
    ImGui::SliderFloat("seconds", &m_notifDuration, 2.f, 12.f, "%.0f s");
    ImGui::Spacing();

    if (ImGui::Button("Reset all achievements", {200,28})) {
        if (ImGui::IsItemActive()) {
            for (auto& a : m_achs) a.unlocked = false;
            SaveState();
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Steam-style bottom-right notification popup
// ─────────────────────────────────────────────────────────────────────────────
void Overlay::DrawNotifications() {
    const ImGuiIO& io = ImGui::GetIO();
    float screenW = io.DisplaySize.x;
    float screenH = io.DisplaySize.y;
    const float popW = 360.f;
    const float popH = 76.f;

    float yOff = 0.f;
    for (auto& n : m_notifQueue) {
        float x = screenW - popW - n.slideX;
        float y = screenH - popH - yOff;

        // Fade out when timeLeft < 0.8s
        float alpha = 1.f;
        if (!n.entering && n.timeLeft < 0.8f)
            alpha = n.timeLeft / 0.8f;

        ImGui::SetNextWindowPos({x, y});
        ImGui::SetNextWindowSize({popW, popH});
        ImGui::SetNextWindowBgAlpha(0.f);

        char wid[32]; snprintf(wid, sizeof(wid), "##notif%p", &n);
        ImGui::Begin(wid, nullptr,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
            ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);

        auto* dl = ImGui::GetWindowDrawList();
        ImVec2 wp = ImGui::GetWindowPos();

        // Background
        dl->AddRectFilled(wp, {wp.x+popW, wp.y+popH},
            IM_COL32(19,17,14,(int)(248*alpha)));
        // Top accent bar (gold)
        dl->AddRectFilled(wp, {wp.x+popW, wp.y+3},
            IM_COL32(201,168,76,(int)(220*alpha)));
        // Progress drain bar at bottom
        float prog = max(0.f, n.entering ? 1.f : n.timeLeft/m_notifDuration);
        dl->AddRectFilled({wp.x,wp.y+popH-2},{wp.x+popW*prog,wp.y+popH},
            IM_COL32(201,168,76,(int)(150*alpha)));

        // Icon box
        dl->AddRectFilled({wp.x,wp.y+3},{wp.x+72,wp.y+popH},
            IM_COL32(10,8,6,(int)(220*alpha)));
        dl->AddLine({wp.x+72,wp.y+3},{wp.x+72,wp.y+popH},
            IM_COL32(42,32,16,(int)(200*alpha)));

        // Icon text (centered in 72px box)
        ImGui::SetCursorPos({16, 14});
        ImGui::PushStyleColor(ImGuiCol_Text, {1,1,1,alpha});
        ImGui::SetWindowFontScale(1.6f);
        ImGui::Text("%s", n.icon.c_str());
        ImGui::SetWindowFontScale(1.f);

        // Label "Achievement Unlocked"
        ImGui::SetCursorPos({80, 8});
        ImGui::PushStyleColor(ImGuiCol_Text, {C::Gold.x,C::Gold.y,C::Gold.z, alpha*0.75f});
        ImGui::SetWindowFontScale(0.72f);
        ImGui::Text("ACHIEVEMENT UNLOCKED");
        ImGui::SetWindowFontScale(1.f);

        // Achievement name
        ImGui::SetCursorPos({80, 26});
        ImGui::PushStyleColor(ImGuiCol_Text, {C::TextLt.x,C::TextLt.y,C::TextLt.z,alpha});
        ImGui::Text("%s", n.name.c_str());

        // Description
        ImGui::SetCursorPos({80, 44});
        ImGui::PushStyleColor(ImGuiCol_Text, {C::TextMid.x,C::TextMid.y,C::TextMid.z,alpha});
        ImGui::SetWindowFontScale(0.82f);
        ImGui::Text("%s", n.desc.c_str());
        ImGui::SetWindowFontScale(1.f);

        ImGui::PopStyleColor(4); // alpha colors

        ImGui::End();
        yOff += popH + 6.f;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
void Overlay::ToggleScreen()  { m_screenVisible = !m_screenVisible; }

void Overlay::PushNotification(const Achievement& ach) {
    Notif n;
    n.name     = ach.name;
    n.desc     = ach.desc;
    n.icon     = ach.icon;
    n.timeLeft = m_notifDuration;
    n.entering = true;
    n.slideX   = 380.f;
    m_notifQueue.push_back(n);
}

bool Overlay::CheckConditions(const Achievement& ach) {
    const uint8_t* data = m_save.SlotData(m_save.ActiveSlot());
    if (!data) return false;
    for (auto& c : ach.conditions) {
        bool met = false;
        if      (c.type == CondType::Bit)  met = ((data[c.offset] >> c.bit) & 1) == 1;
        else if (c.type == CondType::Byte) met = data[c.offset] == c.value;
        if (!met) return false;
    }
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Persistence (JSON — nlohmann/json)
// ─────────────────────────────────────────────────────────────────────────────
void Overlay::SaveState() {
    json j;
    j["hotkey"]   = m_hotkey;
    j["sound"]    = m_soundEnabled;
    j["notifDur"] = m_notifDuration;

    json achArr = json::array();
    for (auto& a : m_achs) {
        json ao;
        ao["id"]       = a.id;
        ao["unlocked"] = a.unlocked;
        json cArr = json::array();
        for (auto& c : a.conditions) {
            json co;
            co["offset"] = c.offset;
            co["type"]   = (int)c.type;
            co["bit"]    = c.bit;
            co["value"]  = c.value;
            co["label"]  = c.label;
            cArr.push_back(co);
        }
        ao["conditions"] = cArr;
        achArr.push_back(ao);
    }
    j["achievements"] = achArr;

    std::ofstream f(m_stateFile);
    f << j.dump(2);
}

void Overlay::LoadState() {
    std::ifstream f(m_stateFile);
    if (!f) return;
    json j;
    try { f >> j; } catch(...) { return; }

    if (j.contains("hotkey"))   m_hotkey        = j["hotkey"];
    if (j.contains("sound"))    m_soundEnabled  = j["sound"];
    if (j.contains("notifDur")) m_notifDuration = j["notifDur"];

    if (!j.contains("achievements")) return;
    for (auto& ao : j["achievements"]) {
        std::string id = ao["id"];
        for (auto& a : m_achs) {
            if (a.id != id) continue;
            a.unlocked = ao.value("unlocked", false);
            a.conditions.clear();
            if (ao.contains("conditions")) {
                for (auto& co : ao["conditions"]) {
                    Condition c{};
                    c.offset = co["offset"];
                    c.type   = (CondType)(int)co["type"];
                    c.bit    = co["bit"];
                    c.value  = co["value"];
                    c.label  = co["label"];
                    a.conditions.push_back(c);
                }
            }
        }
    }
}
