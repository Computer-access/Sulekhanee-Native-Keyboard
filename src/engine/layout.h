// Table types shared by the generated headers and the engine. No Windows headers.
#pragma once
#include <cstddef>
#include <cstdint>

namespace sulekhani {

// KLC "Cap" column bits.
constexpr uint8_t kCapLok = 1;
constexpr uint8_t kSgCap = 2;

// Shift-state bits, same as KLC SHIFTSTATE numbers.
constexpr unsigned kShift = 1;
constexpr unsigned kCtrl = 2;
constexpr unsigned kAlt = 4;

struct KeyDef {
    uint8_t sc;              // scan code (non-extended)
    uint8_t vk;              // virtual key from the KLC
    uint8_t cap;             // kCapLok / kSgCap
    const char16_t* out[8];  // index = shift state; nullptr = -1 (none), u"" = %% (null)
    const char16_t* caps[2]; // SGCap row for states 0 and 1, or nullptr
};

struct VowelDef {
    uint8_t sc;
    uint8_t shift;                // 0 or 1; 2 / 3 = with Caps Lock (SGCap key, D27)
    const char16_t* standalone;   // independent vowel
    const char16_t* matra;        // dependent sign after a consonant; u"" = inherent a
};

// Extension key: pressed right after `before`, it turns it into `after`.
struct ExtDef {
    const char16_t* before;
    const char16_t* after;
};

// Key combination (D32): this key, pressed right after `before`, turns it into `after`
// (Devanagari: . after । gives ॥). level: 0 plain, 1 Shift, 2 Caps Lock, 3 Caps Lock+Shift.
struct ComboDef {
    uint8_t sc;
    uint8_t level;
    const char16_t* before;
    const char16_t* after;
};

struct LayoutDef {
    const KeyDef* keys;
    size_t keyCount;
    const VowelDef* vowels;
    size_t vowelCount;
    const char16_t* avagraha;       // written by key `a` after one of avagrahaAfter (or nullptr)
    const char16_t* avagrahaAfter;
    const ExtDef* ext;              // extension-key combinations (or nullptr)
    size_t extCount;
    uint8_t extSc;                  // scan code of the extension key (unshifted), 0 = none
    const char16_t* nukta;          // extension key after a consonant adds this (or nullptr)
    uint8_t extShift = 0;           // shift state of the extension key (Kannada: 1 = Shift+X, D20)
    const ComboDef* combos = nullptr;  // key combinations (D32)
    size_t comboCount = 0;
};

}  // namespace sulekhani
