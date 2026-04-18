#include "save_reader.h"
#include <fstream>
#include <Windows.h>

// ─────────────────────────────────────────────────────────────────────────────
std::filesystem::path SaveReader::FindSavePath() {
    wchar_t appData[MAX_PATH]{};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appData)))
        return {};

    std::filesystem::path base(appData);
    base /= L"EldenRing";
    if (!std::filesystem::exists(base)) return {};

    // Enumerate SteamID folders (numeric directory names)
    for (auto& entry : std::filesystem::directory_iterator(base)) {
        if (!entry.is_directory()) continue;
        auto candidate = entry.path() / L"ER0000.sl2";
        if (std::filesystem::exists(candidate))
            return candidate;
    }
    return {};
}

// ─────────────────────────────────────────────────────────────────────────────
bool SaveReader::Load(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return false;

    auto size = static_cast<size_t>(f.tellg());
    f.seekg(0);
    m_buf.resize(size);
    f.read(reinterpret_cast<char*>(m_buf.data()), size);
    if (!f) return false;

    m_path      = path;
    m_lastMtime = std::filesystem::last_write_time(path);
    ParseSlots();
    m_activeSlot = DetectActiveSlot();
    return true;
}

bool SaveReader::Reload() {
    if (m_path.empty()) return false;
    return Load(m_path);
}

// ─────────────────────────────────────────────────────────────────────────────
void SaveReader::ParseSlots() {
    m_slots.clear();
    for (int i = 0; i < MAX_SLOTS; ++i) {
        SlotInfo si{};
        si.index = i;
        size_t base = SLOT_START + static_cast<size_t>(i) * SLOT_SIZE;

        if (base + SLOT_SIZE > m_buf.size()) {
            si.valid = false;
            m_slots.push_back(si);
            continue;
        }

        // Validity: first 4 bytes of slot non-zero
        uint32_t magic = *reinterpret_cast<const uint32_t*>(m_buf.data() + base + VALIDITY_OFF);
        si.valid = (magic != 0);

        if (si.valid) {
            // Character name: UTF-16LE at CHARNAME_OFF, up to 16 chars
            const wchar_t* wname = reinterpret_cast<const wchar_t*>(
                m_buf.data() + base + CHARNAME_OFF);
            wchar_t wbuf[17]{};
            wcsncpy_s(wbuf, wname, 16);
            // Convert to UTF-8
            char narrow[64]{};
            WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, narrow, sizeof(narrow), nullptr, nullptr);
            si.charName = narrow;

            // Level
            si.level = m_buf[base + LEVEL_OFF];
        }

        m_slots.push_back(si);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Active slot detection:
// The game updates a "last played" index in the save header.
// Offset 0x1C in the file header (before slots) stores the last slot index
// as a uint32_t. If that's unreliable, fall back to first valid slot.
// ─────────────────────────────────────────────────────────────────────────────
int SaveReader::DetectActiveSlot() const {
    // Try reading header "last slot" field at offset 0x1C
    if (m_buf.size() > 0x20) {
        uint32_t lastSlot = *reinterpret_cast<const uint32_t*>(m_buf.data() + 0x1C);
        if (lastSlot < static_cast<uint32_t>(MAX_SLOTS) && m_slots[lastSlot].valid)
            return static_cast<int>(lastSlot);
    }
    // Fallback: first valid slot
    for (int i = 0; i < MAX_SLOTS; ++i)
        if (m_slots[i].valid) return i;
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
const uint8_t* SaveReader::SlotData(int slot) const {
    if (slot < 0 || slot >= MAX_SLOTS) return nullptr;
    if (!m_slots[slot].valid) return nullptr;
    size_t base = SLOT_START + static_cast<size_t>(slot) * SLOT_SIZE;
    if (base + SLOT_SIZE > m_buf.size()) return nullptr;
    return m_buf.data() + base;
}

bool SaveReader::ReadByte(int slot, uint32_t offset, uint8_t& out) const {
    const uint8_t* data = SlotData(slot);
    if (!data || offset >= SLOT_SIZE) return false;
    out = data[offset];
    return true;
}

bool SaveReader::ReadBit(int slot, uint32_t offset, uint8_t bit, bool& out) const {
    uint8_t byte = 0;
    if (!ReadByte(slot, offset, byte)) return false;
    out = ((byte >> bit) & 1) == 1;
    return true;
}

bool SaveReader::HasChanged() const {
    if (m_path.empty()) return false;
    std::error_code ec;
    auto mtime = std::filesystem::last_write_time(m_path, ec);
    return !ec && (mtime != m_lastMtime);
}
