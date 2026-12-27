// Keeps the HUD crosshair and the marker in the world on one line of sight. No game or UEVR code, so it can be tested alone.
//   You move the crosshair on the HUD panel. A line from your eye through it continues into the world. The point where it
//   lands belongs to some pixel of the game's own flat camera: that is where the real mouse has to be, so clicks land there.
#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

struct V3 { float x, y, z; };
struct Q4 { float w, x, y, z; };
inline V3 operator+(V3 a, V3 b) { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
inline V3 operator*(V3 a, float s) { return {a.x*s, a.y*s, a.z*s}; }
inline float dot(V3 a, V3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x}; }
inline V3 rotate(Q4 q, V3 v) { const V3 u{q.x,q.y,q.z}; const V3 t = cross(u, v) * 2.0f; return v + t*q.w + cross(u, t); }

struct UV {
    float u, v; // 0..1 from the top left
    bool inside() const { return u >= 0 && u <= 1 && v >= 0 && v <= 1; }
};

// A flat picture standing in the room, placed the way UEVR places its HUD panel (OverlayComponent.cpp).
struct Sheet {
    V3 centre, right, up, back; float w, h;
    static Sheet make(V3 origin, Q4 rotation_offset, float pitch_deg, float distance, float w, float h, float side = 0, float rise = 0) {
        const Q4 inv{rotation_offset.w, -rotation_offset.x, -rotation_offset.y, -rotation_offset.z};
        const float half = pitch_deg * 3.14159265f / 360.0f;
        const Q4 tilt{std::cos(half), std::sin(half), 0, 0};
        auto axis = [&](V3 a) { return rotate(inv, rotate(tilt, a)); };
        Sheet s{{}, axis({1,0,0}), axis({0,1,0}), axis({0,0,1}), w, h};
        s.centre = origin - s.back*distance + s.right*side + s.up*rise;
        return s;
    }
    V3 at(UV p) const { return centre + right*((p.u - 0.5f)*w) + up*((0.5f - p.v)*h); }
    // Where does the line from the eye through `through` cross this sheet?
    bool cross_line(V3 eye, V3 through, UV& out) const {
        const V3 dir = through - eye;
        const float facing = dot(dir, back), len = std::sqrt(dot(dir, dir));
        if (len < 1e-4f || facing > -0.05f*len || w <= 0 || h <= 0) return false;
        const float t = dot(centre - eye, back) / facing;
        if (!(t > 0)) return false;
        const V3 d = eye + dir*t - centre;
        out = {0.5f + dot(d, right)/w, 0.5f - dot(d, up)/h};
        return true;
    }
};

struct Aim {
    enum class On { World, Hud, Nothing }; // Nothing = empty HUD with no part of the board behind it
    UV hud{0.5f, 0.5f};                    // the crosshair
    UV mouse{0.5f, 0.5f};                  // where the real mouse has to be
    On on = On::World;

    // Move the crosshair, keeping it on the HUD or on the board.
    void move(float du, float dv, V3 eye, const Sheet& panel, const Sheet& board) {
        const bool was_on_panel = hud.inside();
        hud.u += du; hud.v += dv;
        if (hud.inside()) return;
        UV b{};
        const bool hit = board.cross_line(eye, panel.at(hud), b);
        if (hit && b.inside()) return;
        const UV on_panel{std::clamp(hud.u, 0.0f, 1.0f), std::clamp(hud.v, 0.0f, 1.0f)};
        if (was_on_panel || !hit) { hud = on_panel; return; }
        const UV edge{std::clamp(b.u, 0.0f, 1.0f), std::clamp(b.v, 0.0f, 1.0f)};
        if (!panel.cross_line(eye, board.at(edge), hud)) hud = on_panel;
    }
    // Decide what the crosshair is on and where the real mouse goes.
    void resolve(bool on_button, V3 eye, const Sheet& panel, const Sheet& board) {
        UV b{};
        if (on_button && hud.inside()) { on = On::Hud; mouse = hud; }
        else if (board.cross_line(eye, panel.at(hud), b) && b.inside()) { on = On::World; mouse = b; }
        else { on = On::Nothing; mouse = {std::clamp(hud.u, 0.0f, 1.0f), std::clamp(hud.v, 0.0f, 1.0f)}; }
    }
    // After dragging the map: put the crosshair back over the real mouse.
    void from_mouse(UV m, V3 eye, const Sheet& panel, const Sheet& board) {
        UV h{};
        if (panel.cross_line(eye, board.at(m), h)) hud = h;
    }
};

// A key with two uses: a quick tap goes to the game, holding it is ours.
struct HoldKey {
    int hold_ms = 180;
    bool down = false;
    uint64_t t = 0;
    void press(uint64_t now) { if (!down) { down = true; t = now; } }
    bool held(uint64_t now) const { return down && now - t >= (uint64_t)hold_ms; }
    bool release(uint64_t now) { const bool tap = down && !held(now); down = false; return tap; } // true = tap
};
