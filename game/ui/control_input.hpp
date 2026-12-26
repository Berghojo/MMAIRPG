#pragma once
#include "engine/platform/window.hpp"
#include "game/ui/controls.hpp"

namespace game {

inline bool held(const mm::Input& in, Control c) {
    const ControlBinding& b = controlBinding(c);
    for (int k : b.keys)
        if (k && in.isDown(k)) return true;
    return b.mouse >= 0 && in.mouseDown(b.mouse);
}

inline bool pressed(const mm::Input& in, Control c) {
    const ControlBinding& b = controlBinding(c);
    for (int k : b.keys)
        if (k && in.wasPressed(k)) return true;
    return b.mouse >= 0 && in.mousePressed(b.mouse);
}

inline int pressedIndex(const mm::Input& in, Control c) {
    const ControlBinding& b = controlBinding(c);
    for (size_t i = 0; i < b.keys.size(); ++i)
        if (b.keys[i] && in.wasPressed(b.keys[i])) return int(i);
    return -1;
}

inline int heldIndex(const mm::Input& in, Control c) {
    const ControlBinding& b = controlBinding(c);
    for (size_t i = 0; i < b.keys.size(); ++i)
        if (b.keys[i] && in.isDown(b.keys[i])) return int(i);
    return -1;
}

}  // namespace game
