#pragma once
#include <array>

namespace hud {
// Use the same units as the proportional VGUI resource files. The last
// 130 units belong to the local player's larger panel, not a teammate.
struct Layout {
    int height, columns;
    int px(int units) const { return (height * units + 240) / 480; }
    int x(int i) const { return px(140 * (i % columns)); }
    // Include the voice and incapacitation indicators above each portrait.
    int lift(int count) const { return wraps(count) ? px(68) : 0; }
    int y(int i) const { return i < columns ? 0 : -px(68); }
    bool wraps(int count) const { return count > columns; }
};

inline Layout layout(int width, int height, int count) {
    int space = (width * 480 / height - 130) / 140;
    if (space >= count) return {height, count};
    return {height, (count+1)/2};
}

struct Bindings {
    std::array<int,4> stock{}; // zero for an unused or stale panel
    std::array<int,2> extra{};
};

// Match entity indices rather than characters: multiple survivors can
// share a model.
struct Team {
    std::array<bool,33> connected{};
    int count = 0;
    void add(int id) {
        connected[id] = true;
        ++count;
    }
    std::array<int,2> unlisted(int me, const std::array<int,4>& stock) const {
        if (count < 4 || count > 5 || me < 1 || me > 32 || connected[me]) return {};
        auto remaining = connected;
        remaining[me] = true;
        for (int id : stock) {
            if (id < 1 || id > 32 || !remaining[id]) return {};
            remaining[id] = false;
        }
        std::array<int,2> result{};
        int n = 0;
        for (int i = 1; i <= 32; ++i)
            if (remaining[i] && n < 2) result[n++] = i;
        return result;
    }
    // After a checkpoint or bot takeover the fourth binding can be
    // empty, or still refer to the departed bot. Keep each valid index
    // once, in its original panel. Never try to fill more than two gaps.
    Bindings bindings(const std::array<int,4>& panels) const {
        if (count < 4 || count > 5) return {};
        Bindings result;
        auto remaining = connected;
        int valid = 0;
        for (int i = 0; i < 4; ++i) {
            const int id = panels[i];
            if (id < 1 || id > 32 || !remaining[id]) continue;
            result.stock[i] = id;
            remaining[id] = false;
            ++valid;
        }
        if (valid < 3) return result;
        int n = 0;
        for (int id = 1; id <= 32 && n < 2; ++id)
            if (remaining[id]) result.extra[n++] = id;
        return result;
    }
};

} // namespace hud
