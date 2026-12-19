#pragma once
#include "Session.h"
#include <cstdint>

namespace meowpuut {
enum class InputMode { Pinyin, Zhuyin };

// vk is a Windows virtual-key code; printable is the ASCII character generated
// by the current keyboard layout, or zero if there is none. Modifiers describe
// the key event, not a global keyboard state sampled later.
struct KeyEvent {
    std::uint32_t vk;
    char printable;
    bool shift = false, control = false, alt = false, win = false;
};

// The key as the candidate window knows it (mp_cand_key): an X keysym, 0 for none. The digit keys
// are digits with or without Shift, whatever the layout types there. Ask the window first; a key it
// does not take goes to the session below.
std::uint32_t windowKey(const KeyEvent &event);

// A side-effect-free query for TSF's OnTestKeyDown. The context's session and
// mode must not change between this query and the corresponding OnKeyDown.
bool canHandleKey(const Session &session, InputMode mode, const KeyEvent &event);

// Returns true only when the caller should consume this keydown. The caller
// must not call this for key-up, dead keys, or while handling an OS shortcut.
bool handleKey(Session &session, InputMode mode, const KeyEvent &event);
}
