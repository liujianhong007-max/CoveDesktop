#pragma once
namespace lume::dock {
// Keep only the Windows key and an eligibility bit. Never retain other input.
class WinTap {
    unsigned held = 0;
    bool eligible = false;
public:
    // Mouse chords can only invalidate a still eligible physical Win tap.
    bool NeedsMouseWatch() const noexcept { return eligible; }
    void Cancel() noexcept { eligible = false; }
    bool Key(unsigned vk, bool up, bool injected, bool modified) noexcept {
        const bool win = vk == 91 || vk == 92;
        if (injected || !win) { Cancel(); return false; }
        if (!up) {
            if (!held) { held = vk; eligible = !modified; }
            else if (held != vk || modified) Cancel();
            return false;
        }
        if (held != vk) { Cancel(); return false; }
        held = 0;
        const bool tap = eligible && !modified;
        Cancel();
        return tap;
    }
};
}
