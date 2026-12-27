// Decides what each mouse press means. No game or UEVR code here, so it can be tested alone.
//
//   Right: click = the game's normal right click.  Hold + move = rotate the camera.
//   Left:  click = the game's normal left click.   Hold still  = the game's own "hold to interact".
//          Hold + move = pan the map.
//   Middle: becomes the original right button, so "drag to set squad facing" still exists.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstdlib>
#include <functional>

struct Router {
    enum class State { Idle, Pending, Raw, Gesture };

    // Marks messages we posted ourselves. Windows and Unreal ignore these wParam bits.
    static constexpr WPARAM TAG = 0x00DD5C0000000000ull, TAG_MASK = 0x00FFFF0000000000ull;

    // Settings
    bool rotate_on = true, pan_on = true, middle_is_right = true;
    int drag_px = 6, far_px = 40, drag_ms = 120, hold_ms = 220, click_ms = 35;

    // Set every frame by the game side
    bool can_rotate = false, can_pan = false;
    bool can_click = true; // false = there is nothing under the crosshair, so only drags count

    std::function<void(UINT, WPARAM, LPARAM)> post;

    struct Button {
        State state = State::Idle;
        UINT down_msg = 0;
        WPARAM wp = 0; LPARAM lp = 0;
        uint64_t t = 0;
        POINT at{};
        uint64_t up_due = 0;      // when to finish a replayed click (0 = none)
        uint64_t lost_since = 0;  // button is physically up but we never saw the message
    } left, right;
    bool middle_down = false, middle_ignored = false;
    POINT pan_last{};

    void send(UINT m, WPARAM w, LPARAM l) { post(m, (w & ~TAG_MASK) | TAG, l); }

    static bool is_drag(const Button& b, POINT p, uint64_t now, int px, int far_, int ms) {
        const int d = std::max(std::abs(p.x - b.at.x), std::abs(p.y - b.at.y));
        return d >= far_ || (d >= px && now - b.t >= (uint64_t)ms);
    }

    void finish_click(Button& b, UINT up) {
        if (b.up_due) { b.up_due = 0; send(up, 0, b.lp); }
    }

    bool down(Button& b, UINT up, bool intercept, UINT m, WPARAM w, LPARAM l, POINT p, uint64_t now) {
        finish_click(b, up); // a fast second click: close the first one before starting this one
        b.lost_since = 0;
        if (!intercept) { b.state = State::Raw; return true; }
        b.state = State::Pending; b.down_msg = m; b.wp = w; b.lp = l; b.t = now; b.at = p;
        return false;
    }

    // Returns true if the game should see the message.
    bool on_message(UINT m, WPARAM w, LPARAM l, POINT p, uint64_t now) {
        if ((m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) && (w & TAG_MASK) == TAG) return true;
        switch (m) {
        case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK:
            return down(right, WM_RBUTTONUP, ((rotate_on && can_rotate) || !can_click) && !middle_down, m, w, l, p, now);
        case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
            return down(left, WM_LBUTTONUP, (pan_on && can_pan) || !can_click, m, w, l, p, now);
        case WM_RBUTTONUP: update(p, now); return released(right, WM_RBUTTONUP, w, l, now);
        case WM_LBUTTONUP: update(p, now); return released(left, WM_LBUTTONUP, w, l, now);
        case WM_MBUTTONDOWN: case WM_MBUTTONDBLCLK:
            if (!middle_is_right || !rotate_on || !can_rotate) return true;
            if (right.state != State::Idle || !can_click) { middle_ignored = true; return false; } // right is busy, or nothing to click
            finish_click(right, WM_RBUTTONUP);
            middle_down = true;
            send(m == WM_MBUTTONDOWN ? WM_RBUTTONDOWN : WM_RBUTTONDBLCLK, w, l);
            return false;
        case WM_MBUTTONUP:
            if (middle_ignored) { middle_ignored = false; return false; }
            if (!middle_down) return true;
            middle_down = false;
            send(WM_RBUTTONUP, w, l);
            return false;
        case WM_KILLFOCUS: reset(); return true;
        }
        return true;
    }

    bool released(Button& b, UINT up, WPARAM w, LPARAM l, uint64_t now) {
        const State s = b.state;
        b.state = State::Idle;
        switch (s) {
        case State::Pending: // a plain click: replay it exactly as it was
            if (!can_click) return false;
            send(b.down_msg, b.wp, b.lp);
            b.up_due = now + click_ms;
            return false;
        case State::Gesture:
            if (&b == &right) send(WM_MBUTTONUP, w, l);
            return false;
        default: return true;
        }
    }

    // Promote waiting presses to gestures. Called every frame and before every release.
    void update(POINT p, uint64_t now) {
        if (right.up_due && now >= right.up_due) finish_click(right, WM_RBUTTONUP);
        if (left.up_due && now >= left.up_due) finish_click(left, WM_LBUTTONUP);
        if (right.state == State::Pending && is_drag(right, p, now, drag_px, far_px, drag_ms)) {
            right.state = State::Gesture;
            send(WM_MBUTTONDOWN, MK_MBUTTON, right.lp);
        }
        if (left.state == State::Pending) {
            if (is_drag(left, p, now, drag_px, far_px, drag_ms)) {
                left.state = State::Gesture;
                pan_last = left.at;
            } else if (can_click && now - left.t >= (uint64_t)hold_ms) { // held still: hand over to the game
                left.state = State::Raw;
                send(left.down_msg, left.wp, left.lp);
            }
        }
    }

    // Safety net: if a release was swallowed elsewhere (for example by the UEVR menu), let go.
    void check_lost(Button& b, UINT up, bool physically_down, uint64_t now) {
        if (b.state == State::Idle || physically_down) { b.lost_since = 0; return; }
        if (!b.lost_since) { b.lost_since = now; return; }
        if (now - b.lost_since < 150) return;
        b.lost_since = 0;
        const State s = b.state;
        b.state = State::Idle;
        if (s == State::Raw) send(up, 0, b.lp);
        if (s == State::Gesture && &b == &right) send(WM_MBUTTONUP, 0, b.lp);
    }

    // How far to pan this frame, in pixels.
    bool take_pan(POINT p, int& dx, int& dy) {
        if (left.state != State::Gesture) return false;
        dx = p.x - pan_last.x; dy = p.y - pan_last.y; pan_last = p;
        return dx || dy;
    }

    void reset() {
        finish_click(right, WM_RBUTTONUP);
        finish_click(left, WM_LBUTTONUP);
        if (right.state == State::Gesture) send(WM_MBUTTONUP, 0, right.lp);
        if (middle_down) { middle_down = false; send(WM_RBUTTONUP, 0, 0); }
        // Raw buttons are left to the game, which handles losing focus itself.
        right = Button{}; left = Button{};
    }
};
