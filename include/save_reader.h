#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <filesystem>

// ─────────────────────────────────────────────────────────────────────────────
// Elden Ring Save Format (ER0000.sl2)
//
//  Header:   0x00000000  BND4 magic + global metadata
//  Slot 0:   starts at 0x00000310  (character 1)
//  Slot 1:   starts at 0x00280310  (character 2)
//  …up to slot 9
//  Each slot is exactly SLOT_SIZE bytes.
//
//  "Active slot" detection strategy:
//    • Read the per-slot STEAM_ID / validity marker at SLOT_HEADER_OFFSET.
//    • The game always writes the last played slot's data last in the file,
//      so we can also compare file modification timestamps per-region.
//    • Fallback: pick the first valid (non-zero) slot.
// ─────────────────────────────────────────────────────────────────────────────

struct SlotInfo {
    int         index;       // 0-9
    std::string charName;    // character name (UTF-16 decoded)
    uint8_t     level;       // character level
    bool        valid;       // slot contains a character
};

class SaveReader {
public:
    // How many character slots ER supports
    static constexpr int     MAX_SLOTS     = 10;
    static constexpr size_t  SLOT_SIZE     = 0x280000;
    static constexpr size_t  SLOT_START    = 0x310;
    static constexpr size_t  CHARNAME_OFF  = 0x1C;  // UTF-16LE, 16 chars max
    static constexpr size_t  LEVEL_OFF     = 0x60;
    static constexpr size_t  VALIDITY_OFF  = 0x00;  // 4-byte magic / non-zero = valid

    SaveReader() = default;

    // Find save file automatically (%AppData%\EldenRing\[SteamID]\ER0000.sl2)
    static std::filesystem::path FindSavePath();

    // Load / reload from disk
    bool Load(const std::filesystem::path& path);
    bool Reload(); // re-reads using stored path

    // Which slot is currently active (best guess)
    int  ActiveSlot() const { return m_activeSlot; }

    // All slots
    const std::vector<SlotInfo>& Slots() const { return m_slots; }

    // Raw byte access for a given slot (for condition checking)
    // Returns nullptr if slot is invalid or out of range
    const uint8_t* SlotData(int slot) const;
    size_t         SlotDataSize() const { return SLOT_SIZE; }

    // Read a single byte from a slot at a slot-relative offset
    bool ReadByte(int slot, uint32_t offset, uint8_t& out) const;
    bool ReadBit (int slot, uint32_t offset, uint8_t bit, bool& out) const;

    // True if file has changed on disk since last load
    bool HasChanged() const;

    const std::filesystem::path& Path() const { return m_path; }

private:
    std::filesystem::path              m_path;
    std::vector<uint8_t>               m_buf;
    std::vector<SlotInfo>              m_slots;
    int                                m_activeSlot = 0;
    std::filesystem::file_time_type    m_lastMtime;

    void ParseSlots();
    int  DetectActiveSlot() const;
};
