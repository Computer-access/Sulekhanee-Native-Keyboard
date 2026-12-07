// Typing engine: pure C++17, no Windows headers (testable on any host).
//
// The text service tells the engine which key was pressed and what text is
// directly before the caret (read from the document or remembered, see
// textservice.cpp), or an empty `before` when it cannot know (D11).
#pragma once
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "customkeys.h"
#include "layout.h"

namespace sulekhani {

struct KeyInput {
    unsigned sc = 0;        // scan code (lParam bits 16..23)
    bool extended = false;  // lParam bit 24
    unsigned vk = 0;        // virtual key from the system
    unsigned shift = 0;     // kShift | kCtrl | kAlt
    bool capsLock = false;
};

struct KeyResult {
    bool handled = false;   // true: the key is eaten and `text` is written
    std::u16string text;    // may be empty (inherent a, %% keys)
    unsigned deleteBefore = 0;  // characters before the caret to remove first (x key)
};

class Engine {
public:
    explicit Engine(const LayoutDef& layout) : layout_(layout) {}

    // Would OnKey() handle this key? No side effects (used by OnTestKeyDown).
    bool WouldHandle(const KeyInput& key) const;

    // D16: with the Sulekhanee keyboard layout active, the layout types every
    // key and the engine handles only the keys whose output depends on the
    // text before the caret: vowel keys and the extension key.
    void SetLayoutAssist(bool on) { layoutAssist_ = on; }
    bool LayoutAssist() const { return layoutAssist_; }
    bool IsContextKey(const KeyInput& key) const;

    // What the layout itself types for this key (for the memory of typed text).
    std::u16string LayoutText(const KeyInput& key) const;

    // Process a key. `before` = up to two characters written by us directly
    // before the caret, or empty when the context is not known.
    KeyResult OnKey(const KeyInput& key, std::u16string_view before);

    // Forget the "inherent a" state (focus change, other key, click).
    void Reset() { inherentA_ = false; }

    // D21: the user's own keys ("my keys"); they win over the layout's table.
    void SetCustomKeys(std::vector<CustomKey> keys) {
        custom_ = std::make_shared<const std::vector<CustomKey>>(std::move(keys));
    }
    const CustomKey* FindCustom(const KeyInput& key) const;

    // Any Indic script block U+0900..U+0DFF.
    static bool IsConsonant(char16_t c);
    static bool IsNukta(char16_t c);
    bool EndsWithConsonant(std::u16string_view before) const;

private:
    const KeyDef* FindKey(const KeyInput& key) const;
    const VowelDef* FindVowel(unsigned sc, unsigned shift) const;
    const VowelDef* VowelFor(const KeyDef& k, const KeyInput& key) const;
    bool HasCombo(const KeyDef& k, const KeyInput& key) const;   // D32
    const ComboDef* ComboFor(const KeyDef& k, const KeyInput& key, std::u16string_view before) const;
    // KLC output for the key's shift state (Caps Lock applied); nullptr = -1.
    const char16_t* TableOutput(const KeyDef& k, const KeyInput& key) const;

    const LayoutDef& layout_;
    bool inherentA_ = false;   // last key was `a` after a consonant (wrote nothing)
    bool layoutAssist_ = false;
    std::shared_ptr<const std::vector<CustomKey>> custom_;  // shared: preview copies are cheap
};

}  // namespace sulekhani
