#include "achievements.h"

// ─────────────────────────────────────────────────────────────────────────────
// OFFSET REFERENCE
// All offsets are relative to the start of the active CHARACTER SLOT,
// not the start of the whole .sl2 file.
//
// Character slot layout (ER0000.sl2, each slot ≈ 0x280000 bytes):
//   0x00000000 – 0x00000010 : slot header / validity flags
//   0x00000060              : character level (uint8)
//   0x00000070              : rune count      (uint32 LE)
//   0x18F0000+              : item flags / inventory bits
//
// Cookbook / gesture / grace bits are stored as flag arrays.
// Each item/event has a unique flag ID. The save stores them as
// 1-bit flags packed into bytes.
//
// HOW TO FIND OFFSETS:
//   1. Open this mod's in-game Diff Tool (hotkey F9 → "Diff" tab)
//   2. Take a snapshot, collect the item in-game, wait for auto-save
//   3. Press "Find Changes" → note the changed offset & bit
//   4. Press "Add to Achievement" → assign it
//
// KNOWN OFFSETS (community-researched, Elden Ring 1.12):
// These are EXAMPLES — verify with the diff tool for your version.
// ─────────────────────────────────────────────────────────────────────────────

// Helper: bit condition at slot-relative offset
static Condition Bit(uint32_t offset, uint8_t bit, const std::string& label) {
    return Condition{ CondType::Bit, offset, bit, 0, 0, 0, label };
}

// Helper: exact byte value
static Condition Byte(uint32_t offset, uint8_t val, const std::string& label) {
    return Condition{ CondType::Byte, offset, 0, val, 0, 0, label };
}

std::vector<Achievement> BuildAchievementList() {
    return {

        // ── COLLECTOR ────────────────────────────────────────────────────────

        {   "master_chef",
            "Master Chef",
            "Found every Cookbook in the Lands Between.",
            "Collector", "📖",
            {
                // Each cookbook has its own flag bit.
                // Fill these in using the Diff Tool after collecting each one.
                // Example (placeholder — update with real offsets):
                // Bit(0x1901D0, 0, "Prisoner's Cookbook [1]"),
                // Bit(0x1901D0, 1, "Prisoner's Cookbook [2]"),
                // … add all 28 cookbooks here
            }
        },

        {   "all_gestures",
            "The Sociable Tarnished",
            "Collected all 100 Gestures.",
            "Collector", "🤝",
            {
                // Bit(0xXXXXXX, Y, "Gesture: Calm Down"),
                // …
            }
        },

        {   "leg_weapons",
            "Arsenal of Legend",
            "Obtained all Legendary Armaments.",
            "Collector", "🗡️",
            {
                // Bit(0xXXXXXX, Y, "Grafted Blade Greatsword"),
                // …
            }
        },

        {   "all_sorceries",
            "Sorcerer Supreme",
            "Learned every sorcery.",
            "Collector", "🔮",
            {}
        },

        {   "all_incantations",
            "Sacred Servant",
            "Learned every incantation.",
            "Collector", "✝️",
            {}
        },

        // ── EXPLORER ─────────────────────────────────────────────────────────

        {   "all_graces",
            "Wandering Tarnished",
            "Discovered every Site of Grace.",
            "Explorer", "✨",
            {}
        },

        {   "all_map_fragments",
            "Cartographer",
            "Collected every Map Fragment.",
            "Explorer", "🗺️",
            {}
        },

        // ── CHALLENGE ────────────────────────────────────────────────────────

        {   "no_hit_margit",
            "Margit's Bane",
            "Defeated Margit, The Fell Omen without taking a hit.",
            "Challenge", "⚔️",
            {}  // manual only — no save flag for "took 0 damage"
        },

        {   "no_hit_malenia",
            "Blade of Miquella",
            "Defeated Malenia without taking a hit.",
            "Challenge", "🌸",
            {}
        },

        {   "lone_wolf",
            "Lone Wolf",
            "Completed the game with no Spirit Ashes or Co-op.",
            "Challenge", "🐺",
            {}
        },

        // ── COMPLETIONIST ────────────────────────────────────────────────────

        {   "all_endings",
            "All Endings",
            "Witnessed every possible ending.",
            "Completionist", "🌙",
            {}
        },

        // ── MEME ─────────────────────────────────────────────────────────────

        {   "dressmaker",
            "Dressmaker's Regret",
            "Got hit by Boc the Seamster.",
            "Meme", "🧵",
            {}
        },

    };
}
