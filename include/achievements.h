#pragma once
#include <string>
#include <vector>
#include <functional>

// ── Condition Types ──────────────────────────────────────────────────────────
// A condition checks one thing inside the save buffer.
// All conditions in an achievement must be true for it to unlock.

enum class CondType { Bit, Byte, ByteRange };

struct Condition {
    CondType    type;
    uint32_t    offset;   // byte offset in the character slot
    uint8_t     bit;      // for Bit type: which bit (0-7)
    uint8_t     value;    // for Byte type: expected value
    uint8_t     min, max; // for ByteRange type
    std::string label;    // human-readable label shown in UI
};

// ── Achievement ──────────────────────────────────────────────────────────────
struct Achievement {
    std::string              id;
    std::string              name;
    std::string              desc;
    std::string              category; // "Collector", "Challenge", "Explorer" …
    std::string              icon;     // emoji
    std::vector<Condition>   conditions; // empty = manual-only
    bool                     unlocked = false;
};

// ── Registry ─────────────────────────────────────────────────────────────────
// Returns the full list of achievements.
// Conditions with empty vectors = manual fire only (add via in-game editor).
std::vector<Achievement> BuildAchievementList();
