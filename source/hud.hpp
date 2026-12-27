// HUD position control. No game or UEVR code here, so it can be tested alone.
//   Hold the key + mouse wheel or mouse up/down = raise or lower the HUD.
//   Hold the key + mouse left/right = slide the HUD sideways.
//   Tap the key = switch between your own height and UEVR's original (matched to the board).
#pragma once
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>

struct Hud {
    // Read by the rendering side, so these are atomic.
    std::atomic<bool> own_height{false};
    std::atomic<float> angle{-5.0f};       // degrees; 0 = eye level, negative = lower
    std::atomic<float> side{0.0f};         // metres; negative = left, positive = right
    std::atomic<float> camera_pitch{0.0f}; // where the original HUD currently sits

    float step = 2.0f, px_per_degree = 15.0f, metres_per_px = 0.003f;
    bool held = false, adjusted = false, moving = false, dirty = false;
    uint64_t t = 0;
    POINT anchor{};

    static float wrap(float a) { a = std::fmod(a, 360.0f); return a > 180 ? a - 360 : a < -180 ? a + 360 : a; }

    void adjust(float degrees) {
        start();
        angle = std::clamp(angle + degrees, -80.0f, 60.0f);
    }
    void slide(float metres) {
        start();
        side = std::clamp(side + metres, -2.0f, 2.0f);
    }
    void start() { // begin from where the HUD is now
        if (!own_height) { angle = wrap(camera_pitch); side = 0.0f; own_height = true; }
        adjusted = dirty = true;
    }
    // Only a real adjustment counts as "down", or every tap would flicker the pointers.
    const char* state() const { return held && adjusted ? "down" : own_height ? "own" : "matched"; }
    float side_now() const { return own_height ? side.load() : 0.0f; } // the original position stays centred
    void key_down(POINT p, uint64_t now) {
        if (held) return; // key repeat
        held = true; adjusted = moving = false; anchor = p; t = now;
    }
    void key_up(uint64_t now) {
        if (!held) return;
        held = false;
        if (!adjusted && now - t < 400) { own_height = !own_height; dirty = true; }
    }
    void cancel() { held = false; }
    bool wheel(int delta) {
        if (!held) return false;
        adjust(step * delta / 120.0f);
        return true;
    }
    // Returns true if the cursor should be put back at the anchor.
    bool mouse(POINT p) {
        if (!held) return false;
        const int dx = p.x - anchor.x, dy = p.y - anchor.y;
        if (!moving && std::max(std::abs(dx), std::abs(dy)) < 8) return false; // ignore small bumps, so a tap stays a tap
        moving = true;
        if (dy) adjust(-dy / px_per_degree);
        if (dx) slide(dx * metres_per_px);
        return dx != 0 || dy != 0;
    }

    // Around UEVR's camera calculation. UEVR takes the HUD tilt from this pitch, then discards it for the 3D view.
    struct Saved { float pitch, set, yaw, roll; bool active; };
    Saved before(float& pitch, float yaw, float roll) {
        camera_pitch = pitch;
        Saved s{pitch, pitch, yaw, roll, own_height};
        if (s.active) s.set = pitch = angle;
        return s;
    }
    // In flat-screen mode UEVR leaves the rotation alone, so give the game its real pitch back.
    static void after(const Saved& s, float& pitch, float yaw, float roll) {
        if (s.active && pitch == s.set && yaw == s.yaw && roll == s.roll) pitch = s.pitch;
    }
};
