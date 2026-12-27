// Aliens: Dark Descent VR - mouse camera controls (UEVR plugin). See router.hpp for the rules.
#define NOMINMAX
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <set>
#include <string>
#include <vector>
#include "uevr/Plugin.hpp"
#include "router.hpp"
#include "hud.hpp"
#include "aim.hpp"

using namespace uevr;
using UObj = API::UObject;

struct Vec { float x, y, z; };

static HMODULE self_module() {
    HMODULE m{};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCWSTR)&self_module, &m);
    return m;
}

class DarkDescentInput : public Plugin {
    Router r;
    Hud hud;
    HoldKey tab;
    int swap_key = VK_TAB;
    LPARAM swap_key_l = 0;
    uint64_t tap_up_due = 0; // finish a Tab tap that we passed on
    bool in_mission = false;
    int hud_key = VK_OEM_3;
    std::wstring ini;
    std::mutex mtx;
    HWND wnd{};
    float pan_speed = 1.0f;
    std::set<std::string> said;
    uint64_t hud_key_lost = 0, swap_key_lost = 0;
    float side_applied = 1000.0f; // not applied yet
    UObj* ui_helper{};
    std::string state_told;
    int ticks_since_told = 0;

    // Crosshair and marker on one line of sight (see aim.hpp)
    enum class Pause { None, Click, Keep, Drag }; // why we left the mouse alone, so we know how to pick up again
    Aim aim;
    bool aiming = false, covered = false, on_button = false, flat_screen = false;
    bool game_says_ui = false; // the game's own "mouse is over the UI" check
    uint64_t next_note = 0; int notes = 0;
    POINT last{};               // where we last put the mouse, in window pixels
    Pause pause = Pause::None;
    uint64_t resume_at = 0, next_settings = 0, next_test = 0, next_scan = 0;
    float ui_distance = 2.5f, ui_size = 0, ui_up = 0, world_scale = 8, board_distance = 2.5f;
    std::atomic<float> world_to_meters{100.0f};
    std::vector<UObj*> buttons;
    std::string pointer = "menu";

    // A native game function, looked up once. (Looking it up per object would be slow.)
    struct Native {
        const wchar_t* path; API::UFunction* fn{}; int ret = 0; bool tried = false;
        bool ready() {
            if (!tried) {
                tried = true;
                fn = API::get()->find_uobject<API::UFunction>(path);
                auto p = fn ? fn->find_property(L"ReturnValue") : nullptr;
                if (p && fn->get_properties_size() <= 200) ret = p->get_offset(); else fn = nullptr;
                if (!fn) API::get()->log_info("[DarkDescentVR] buttons: missing %s", narrow(path).c_str());
            }
            return fn != nullptr;
        }
        template <typename T> T call(UObj* o) {
            alignas(16) uint8_t buf[256]{};
            o->process_event(fn, buf);
            T v{}; memcpy(&v, buf + ret, sizeof(T));
            return v;
        }
    };
    Native f_geometry{L"Function /Script/UMG.Widget.GetCachedGeometry"}, f_under{L"Function /Script/UMG.SlateBlueprintLibrary.IsUnderLocation"},
           f_visibility{L"Function /Script/UMG.Widget.GetVisibility"}, f_opacity{L"Function /Script/UMG.Widget.GetRenderOpacity"},
           f_parent{L"Function /Script/UMG.Widget.GetParent"}, f_active{L"Function /Script/UMG.WidgetSwitcher.GetActiveWidget"},
           f_in_viewport{L"Function /Script/UMG.UserWidget.IsInViewport"};
    API::UClass *c_button{}, *c_flagged{}, *c_user{}, *c_switcher{}, *c_tree{};
    UObj* slate_library{};
    int under_at = -1;

    static API::UClass* find_class(const wchar_t* n) { return API::get()->find_uobject<API::UClass>(n); }

    bool buttons_ready() {
        if (!c_button) {
            c_button = find_class(L"Class /Script/UMG.Button");
            c_flagged = find_class(L"Class /Script/Tinda_Widget.Tinda_UserWidget");
            c_user = find_class(L"Class /Script/UMG.UserWidget");
            c_switcher = find_class(L"Class /Script/UMG.WidgetSwitcher");
            c_tree = find_class(L"Class /Script/UMG.WidgetTree");
            if (auto c = find_class(L"Class /Script/UMG.SlateBlueprintLibrary")) slate_library = c->get_class_default_object();
        }
        const bool ok = c_button && c_flagged && c_user && c_switcher && c_tree && slate_library && f_geometry.ready() && f_under.ready()
            && f_visibility.ready() && f_opacity.ready() && f_parent.ready() && f_active.ready() && f_in_viewport.ready();
        if (ok && under_at < 0) if (auto p = f_under.fn->find_property(L"AbsoluteCoordinate")) under_at = p->get_offset();
        return ok && under_at > 0 && under_at <= 200;
    }

    bool under(UObj* widget, POINT screen) {
        alignas(16) uint8_t buf[256]{};
        widget->process_event(f_geometry.fn, buf); // returns only the geometry, which is also the first input below
        const float xy[2]{(float)screen.x, (float)screen.y};
        memset(buf + under_at, 0, sizeof(buf) - under_at);
        memcpy(buf + under_at, xy, sizeof(xy));
        slate_library->process_event(f_under.fn, buf);
        return buf[f_under.ret] != 0;
    }

    // Is this widget, and everything it sits in, really on screen and clickable?
    bool on_screen(UObj* w) {
        for (int i = 0; w && i < 64; i++) {
            const auto v = f_visibility.call<uint8_t>(w); // 0 visible, 4 = only its children take clicks
            if ((v != 0 && v != 4) || f_opacity.call<float>(w) < 0.05f) return false;
            if (auto parent = f_parent.call<UObj*>(w)) {
                if (parent->is_a(c_switcher) && f_active.call<UObj*>(parent) != w) return false;
                w = parent;
                continue;
            }
            UObj* outer = w->get_outer();
            if (outer && outer->is_a(c_tree)) { w = outer->get_outer(); continue; } // top of one layout: go to the widget that owns it
            return w->is_a(c_user) && f_in_viewport.call<uint8_t>(w) != 0;
        }
        return false;
    }

    // Is there a HUD button at a and/or at b? (screen pixels)
    void find_buttons(POINT a, bool want_a, POINT b, POINT corner1, POINT corner2, uint64_t now, bool& at_a, bool& at_b) {
        at_a = at_b = false;
        if (now >= next_scan) {
            next_scan = now + 1000;
            buttons.clear();
            for (auto o : c_button->get_objects_matching(false)) buttons.push_back(o);
            for (auto o : c_flagged->get_objects_matching(false)) if (o->get_bool_property(L"IsClickBlockerWidget")) buttons.push_back(o);
        }
        for (auto o : buttons) {
            if (!API::UObjectHook::exists(o)) continue;
            const bool ua = want_a && !at_a && under(o, a), ub = !at_b && under(o, b);
            if ((!ua && !ub) || !on_screen(o)) continue;
            if (under(o, corner1) && under(o, corner2)) continue; // a full-screen backdrop, not a button
            if (ua) once("buttons: crosshair on " + narrow(o->get_class()->get_fname()->to_string()));
            at_a |= ua;
            // A prompt floating on a crate or door belongs to that crate, so it does not block a click there.
            if (ub && narrow(o->get_full_name()).find("Interact") == std::string::npos) at_b = true;
        }
    }

    static POINT pixel(UV p, const RECT& rc) { return {std::lround(p.u * (rc.right - 1)), std::lround(p.v * (rc.bottom - 1))}; }
    void put_mouse(POINT client) { last = client; POINT s = client; ClientToScreen(wnd, &s); SetCursorPos(s.x, s.y); }

    bool clickable() const {
        if (aim.on == Aim::On::Nothing) return game_says_ui; // a button our own search missed
        return !(aim.on == Aim::On::World && covered);
    }

    // Every frame: read how far you moved the mouse, move the crosshair by that much, and put the real mouse
    // on the part of the board that lies behind it.
    void update_pointer(UObj* pc, uint64_t now) {
        r.can_click = true;
        RECT rc{};
        if (GetForegroundWindow() != wnd || !GetClientRect(wnd, &rc) || rc.right < 100 || rc.bottom < 100) { aiming = false; pointer = "menu"; return; }
        if (now >= next_settings) {
            next_settings = now + 250;
            try {
                ui_distance = API::VR::get_mod_value<float>("UI_Distance");
                ui_size = API::VR::get_mod_value<float>("UI_Size");
                ui_up = API::VR::get_mod_value<float>("UI_Y_Offset");
                world_scale = API::VR::get_mod_value<float>("VR_WorldScale");
                flat_screen = API::VR::get_mod_value<bool>("VR_2DScreenMode");
            } catch (...) { ui_size = 0; }
        }
        POINT p{}; GetCursorPos(&p); ScreenToClient(wnd, &p);
        const bool gesture = r.left.state == Router::State::Gesture || r.right.state == Router::State::Gesture;

        UObj* cam = object_property(pc, L"PlayerCameraManager");
        float fov = 0; Vec eye_at{}, eye_rot{};
        const bool plain = flat_screen || !API::VR::is_hmd_active() || ui_size <= 0 || ui_distance <= 0 || world_scale <= 0 || !cam
            || !get(cam, L"GetFOVAngle", fov) || fov < 5 || fov > 170 || !get(cam, L"GetCameraLocation", eye_at) || !get(cam, L"GetCameraRotation", eye_rot);
        if (!r.can_rotate || plain) { // menus, the map, the flat screen: an ordinary mouse
            if (aiming && !gesture) put_mouse(pixel({std::clamp(aim.hud.u, 0.0f, 1.0f), std::clamp(aim.hud.v, 0.0f, 1.0f)}, rc)); // stay where the crosshair was
            aiming = false; pause = Pause::None; resume_at = 0;
            pointer = r.can_rotate ? "flat" : "menu";
            return;
        }

        const auto pose = API::VR::get_pose(API::VR::get_hmd_index());
        const auto o = API::VR::get_standing_origin();
        const auto q = API::VR::get_rotation_offset();
        const V3 eye{pose.position.x, pose.position.y, pose.position.z}, origin{o.x, o.y, o.z};
        const Q4 turn{q.w, q.x, q.y, q.z};
        const float uw = (float)API::VR::get_ui_width(), uh = (float)API::VR::get_ui_height();
        const float aspect = uw > 0 && uh > 0 ? uw / uh : (float)rc.right / rc.bottom;
        const float pitch = Hud::wrap(eye_rot.x);
        const Sheet panel = Sheet::make(origin, turn, hud.own_height ? hud.angle.load() : pitch, ui_distance, ui_size * aspect, ui_size, hud.side_now(), ui_up);
        // The board is as far away as the spot the marker is on.
        const float rad = 3.14159265f / 180;
        Vec spot{};
        if (aiming && aim.on == Aim::On::World && get(pc, L"GetCursorLocation", spot) && (spot.x || spot.y || spot.z)) {
            const float depth = ((spot.x-eye_at.x)*std::cos(pitch*rad)*std::cos(eye_rot.y*rad) + (spot.y-eye_at.y)*std::cos(pitch*rad)*std::sin(eye_rot.y*rad)
                              + (spot.z-eye_at.z)*std::sin(pitch*rad)) / (world_to_meters * world_scale);
            if (depth > 0.2f && depth < 30) board_distance += (depth - board_distance) * 0.3f;
        }
        const float bw = 2 * board_distance * std::tan(fov * rad / 2);
        const Sheet board = Sheet::make(origin, turn, pitch, board_distance, bw, bw * rc.bottom / rc.right);

        if (!aiming) {
            aiming = true; pause = Pause::None; resume_at = 0; last = p; on_button = covered = false; next_test = 0;
            aim.hud = {(float)p.x / (rc.right - 1), (float)p.y / (rc.bottom - 1)};
            once("aim: crosshair and marker on one line");
        }

        // While you drag, click or adjust the HUD, the mouse is yours.
        const bool waiting = r.left.state == Router::State::Pending || r.right.state == Router::State::Pending || r.left.up_due || r.right.up_due;
        if (r.right.state == Router::State::Gesture || hud.held) { pause = Pause::Keep; resume_at = 0; pointer = hud.held ? "down" : "rotate"; return; }
        if (r.left.state == Router::State::Gesture) { pause = Pause::Drag; resume_at = 0; pointer = "drag"; return; }
        if (waiting) { if (pause == Pause::None) pause = Pause::Click; r.can_click = clickable(); return; }
        float du = 0, dv = 0;
        if (pause == Pause::Keep) { // give the game time to see the release before the mouse moves
            if (!resume_at) resume_at = now + 40;
            if (now < resume_at) return;
        } else if (pause == Pause::Drag) {
            aim.from_mouse({(float)p.x / (rc.right - 1), (float)p.y / (rc.bottom - 1)}, eye, panel, board);
        } else {
            du = (float)(p.x - last.x) / (rc.right - 1); dv = (float)(p.y - last.y) / (rc.bottom - 1);
        }
        pause = Pause::None; resume_at = 0;

        aim.move(du, dv, eye, panel, board);
        const bool pressed = r.left.state == Router::State::Raw || r.middle_down; // finish on what you started on
        const bool force_hud = tab.held(now);
        if (now >= next_test && !pressed) {
            next_test = now + 40;
            if (buttons_ready()) {
                POINT a = pixel(aim.hud, rc), b = pixel(aim.mouse, rc), c1{rc.right * 3 / 100, rc.bottom * 3 / 100}, c2{rc.right * 97 / 100, rc.bottom * 97 / 100};
                for (POINT* x : {&a, &b, &c1, &c2}) ClientToScreen(wnd, x);
                find_buttons(a, aim.hud.inside(), b, c1, c2, now, on_button, covered);
            }
        }
        if (force_hud && !aim.hud.inside()) { aim.hud.u = std::clamp(aim.hud.u, 0.0f, 1.0f); aim.hud.v = std::clamp(aim.hud.v, 0.0f, 1.0f); }
        aim.resolve(on_button || force_hud, eye, panel, board);
        const POINT want = pixel(aim.mouse, rc);
        if (want.x != p.x || want.y != p.y) put_mouse(want); else last = p;

        const bool blocked = aim.on == Aim::On::World && covered;
        if (blocked) once("aim: a HUD button covers this spot on the flat screen, so clicks are ignored there");
        r.can_click = clickable();
        if (now >= next_note && notes < 60) { // a few numbers for troubleshooting
            next_note = now + 5000; notes++;
            API::get()->log_info("[DarkDescentVR] aim: on %s, crosshair %.2f %.2f, mouse %.2f %.2f, board %.2f m, camera %.0f, HUD %.0f, head %.2f %.2f %.2f",
                aim.on == Aim::On::World ? (blocked ? "covered board" : "board") : aim.on == Aim::On::Hud ? "HUD" : "nothing", (double)aim.hud.u, (double)aim.hud.v,
                (double)aim.mouse.u, (double)aim.mouse.v, (double)board_distance, (double)pitch, (double)(hud.own_height ? hud.angle.load() : pitch),
                (double)(eye.x - origin.x), (double)(eye.y - origin.y), (double)(eye.z - origin.z));
        }
        if (aim.on == Aim::On::Hud) { r.can_pan = false; pointer = "hud"; return; }
        if (aim.on == Aim::On::Nothing) { r.can_pan = true; pointer = "hud"; return; }
        const POINT at = pixel(aim.hud, rc);
        pointer = aim.hud.inside() ? "aim;" + std::to_string(at.x - want.x) + ";" + std::to_string(at.y - want.y) : "aim;-;-";
    }

    // True once a key has been up for a while without us seeing its release message.
    // (Straight away would be too soon: the message is often still on its way, and a tap would be lost.)
    static bool lost(bool we_think_down, int vk, uint64_t now, uint64_t& since) {
        if (!we_think_down || (GetAsyncKeyState(vk) & 0x8000)) { since = 0; return false; }
        if (!since) { since = now; return false; }
        if (now - since < 150) return false;
        since = 0;
        return true;
    }

    // Keys we pass on carry this in the repeat count, which Unreal does not read.
    static constexpr LPARAM KEY_TAG = 0x5D5C;
    void send_key(UINT m) { if (wnd) PostMessageW(wnd, m, swap_key, (swap_key_l & 0x01FF0000) | KEY_TAG | (m == WM_KEYUP ? 0xC0000000LL : 0)); }

    float number(const wchar_t* section, const wchar_t* key, float fallback) {
        wchar_t s[64]{};
        GetPrivateProfileStringW(section, key, L"", s, 64, ini.c_str());
        wchar_t* end{};
        const float v = std::wcstof(s, &end);
        return end != s && std::isfinite(v) ? v : fallback;
    }
    void save_hud() {
        if (!hud.dirty) return;
        hud.dirty = false;
        wchar_t s[32]{};
        swprintf_s(s, L"%.1f", hud.angle.load());
        WritePrivateProfileStringW(L"Hud", L"OwnHeight", hud.own_height ? L"1" : L"0", ini.c_str());
        WritePrivateProfileStringW(L"Hud", L"Angle", s, ini.c_str());
        swprintf_s(s, L"%.3f", hud.side.load());
        WritePrivateProfileStringW(L"Hud", L"Side", s, ini.c_str());
        API::get()->log_info("[DarkDescentVR] HUD: %s, %.1f degrees, %.2f m sideways", hud.own_height ? "own position" : "matched to the board", (double)hud.angle.load(), (double)hud.side.load());
    }

    void once(const std::string& s) {
        if (said.insert(s).second) API::get()->log_info("[DarkDescentVR] %s", s.c_str());
    }

    // One call to a game function: named inputs, then read ReturnValue.
    struct Call {
        UObj* obj; API::UFunction* fn{}; std::vector<uint8_t> buf;
        Call(UObj* o, const wchar_t* name) : obj(o) {
            if (o && o->get_class()) fn = o->get_class()->find_function(name);
            if (fn) buf.resize((size_t)std::max(fn->get_properties_size(), 0) + 64);
        }
        explicit operator bool() const { return fn != nullptr; }
        void* at(const wchar_t* name) {
            auto p = fn->find_property(name);
            return p ? buf.data() + p->get_offset() : nullptr;
        }
        template <typename T> void set(const wchar_t* name, const T& v) { if (auto p = at(name)) memcpy(p, &v, sizeof(T)); }
        void run() { obj->process_event(fn, buf.data()); }
        template <typename T> T ret() { T v{}; if (auto p = at(L"ReturnValue")) memcpy(&v, p, sizeof(T)); return v; }
    };

    bool yes(UObj* o, const wchar_t* name) {
        Call c{o, name};
        if (!c) { once("not available here: " + narrow(name)); return false; }
        c.run();
        return c.ret<uint8_t>() != 0;
    }
    template <typename T> bool get(UObj* o, const wchar_t* name, T& out) {
        Call c{o, name};
        if (!c) return false;
        c.run(); out = c.ret<T>();
        return true;
    }
    static std::string narrow(const std::wstring& w) { return std::string(w.begin(), w.end()); }

    static UObj* object_property(UObj* o, const wchar_t* name) {
        if (!o) return nullptr;
        auto p = o->get_property_data<UObj*>(name);
        return p ? *p : nullptr;
    }

    // Only take over the mouse during normal mission play, never in menus or on the map.
    void update_permissions(UObj* pc) {
        r.can_rotate = r.can_pan = in_mission = game_says_ui = false;
        if (!pc) return;
        Call gui_call{pc, L"GetTMMainGUI"};
        if (!gui_call) return; // not in a mission
        gui_call.run();
        UObj* gui = gui_call.ret<UObj*>();
        if (!gui) return;
        in_mission = true;
        for (auto f : {L"IsEscapeMenuVisible", L"IsInMinimap", L"IsModalWindowOpen", L"IsActionMenuOpen",
                       L"IsInCinematicMode", L"IsInSecurityCameraView"})
            if (yes(pc, f)) { once("mouse camera paused by " + narrow(f)); return; }
        r.can_rotate = true;

        if (!ui_helper) // the check is a static function, so it is called on the class itself
            if (auto c = API::get()->find_uobject<API::UClass>(L"Class /Script/Tinda_Widget.Tinda_UserWidget")) ui_helper = c->get_class_default_object();
        game_says_ui = ui_helper && yes(ui_helper, L"IsCursorHoverClickBlockerWidget");
        void* skill{};
        get(pc, L"GetSelectedSkill", skill);
        if (skill) { once("pan paused: a skill is selected"); return; } // aiming a skill: left mouse belongs to the game
        if (game_says_ui) { once("pan paused: mouse is over the UI"); return; } // over a button or panel
        r.can_pan = true; once("pan: allowed");
    }

    bool move_camera(UObj* pawn, Vec delta) {
        Call c{pawn, L"K2_AddActorWorldOffset"};
        if (!c) return false;
        c.set(L"DeltaLocation", delta);
        c.set<uint8_t>(L"bSweep", 1); // respect the game's own camera walls
        c.run();
        return true;
    }

    void pan(UObj* pc, int dx, int dy) {
        UObj* pawn = object_property(pc, L"Pawn");
        UObj* cam = object_property(pc, L"PlayerCameraManager");
        Vec eye{}, rot{}, pos{}; float fov = 0; RECT rc{};
        if (!pawn || !cam || !get(cam, L"GetCameraLocation", eye) || !get(cam, L"GetCameraRotation", rot)
            || !get(cam, L"GetFOVAngle", fov) || !get(pawn, L"K2_GetActorLocation", pos)
            || !GetClientRect(wnd, &rc) || rc.right <= 0 || fov < 5 || fov > 170) {
            once("pan: camera not available");
            return;
        }
        once("pan: moving " + narrow(pawn->get_class()->get_full_name()));

        // How much ground one pixel covers, so the ground stays under the cursor.
        const float rad = 3.14159265f / 180.0f;
        float dist = std::sqrt((eye.x-pos.x)*(eye.x-pos.x) + (eye.y-pos.y)*(eye.y-pos.y) + (eye.z-pos.z)*(eye.z-pos.z));
        if (dist < 300 || dist > 10000) { once("pan: unusual camera distance " + std::to_string(dist)); dist = 1500; }
        const float unit = pan_speed * 2 * dist * std::tan(fov * rad / 2) / rc.right;
        const float pitch = rot.x * rad, yaw = rot.y * rad;
        const float side = -dx * unit, ahead = dy * unit / std::max(0.35f, std::abs(std::sin(pitch)));
        const Vec d{std::cos(yaw)*ahead - std::sin(yaw)*side, std::sin(yaw)*ahead + std::cos(yaw)*side, 0};

        // One axis at a time, so the camera slides along a wall instead of sticking to it.
        if (!move_camera(pawn, {d.x, 0, 0}) || !move_camera(pawn, {0, d.y, 0})) { once("pan: cannot move the camera"); return; }

        Vec after{};
        get(pawn, L"K2_GetActorLocation", after);
        const float want = std::hypot(d.x, d.y), got = std::hypot(after.x-pos.x, after.y-pos.y);
        if (want > 5) once(got > want * 0.5f ? "pan: camera moved as asked" : "pan: camera was blocked at least once");
    }

public:
    void on_initialize() override {
        wchar_t path[MAX_PATH]{};
        GetModuleFileNameW(self_module(), path, MAX_PATH);
        ini = path;
        ini = ini.substr(0, ini.find_last_of(L'.')) + L".ini";
        auto num = [&](const wchar_t* k, int d) { return (int)GetPrivateProfileIntW(L"Mouse", k, d, ini.c_str()); };
        r.rotate_on = num(L"RightHoldRotates", 1) != 0;
        r.pan_on = num(L"LeftDragPans", 1) != 0;
        r.middle_is_right = num(L"MiddleSetsFacing", 1) != 0;
        r.drag_px = std::clamp(num(L"DragPixels", 6), 1, 200);
        r.hold_ms = std::clamp(num(L"LeftHoldMilliseconds", 220), 130, 2000);
        pan_speed = std::clamp(num(L"PanSpeedPercent", 100), 10, 1000) / 100.0f;
        hud_key = (int)number(L"Hud", L"Key", (float)VK_OEM_3);
        hud.step = std::clamp(number(L"Hud", L"WheelStepDegrees", 2.0f), 0.1f, 20.0f);
        hud.own_height = number(L"Hud", L"OwnHeight", 0) != 0;
        hud.angle = std::clamp(number(L"Hud", L"Angle", -5.0f), -80.0f, 60.0f);
        swap_key = (int)number(L"Hud", L"CrosshairKey", (float)VK_TAB);
        hud.side = std::clamp(number(L"Hud", L"Side", 0.0f), -2.0f, 2.0f);
        r.post = [this](UINT m, WPARAM w, LPARAM l) { if (wnd) PostMessageW(wnd, m, w, l); };
        once("Mouse plugin loaded");
    }

    bool on_message(HWND h, UINT m, WPARAM w, LPARAM l) override {
        switch (m) {
        case WM_KEYDOWN: case WM_SYSKEYDOWN: case WM_KEYUP: case WM_SYSKEYUP: {
            if ((int)w == swap_key && swap_key != 0) {
                std::scoped_lock _{mtx};
                if ((l & 0xFFFF) == KEY_TAG) return true; // passed on by us
                const bool key_down = m == WM_KEYDOWN || m == WM_SYSKEYDOWN;
                wnd = h;
                if (key_down && !tab.down) {
                    if (!r.can_rotate || GetKeyState(VK_MENU) < 0) return true; // menus and Alt+Tab: not ours
                    swap_key_l = l;
                }
                if (key_down) { tab.press(GetTickCount64()); return false; }
                if (!tab.down) return true;
                if (tab.release(GetTickCount64())) { send_key(WM_KEYDOWN); tap_up_due = GetTickCount64() + 35; }
                return false;
            }
            if ((int)w != hud_key) return true;
            std::scoped_lock _{mtx};
            wnd = h;
            POINT p{}; GetCursorPos(&p);
            if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) hud.key_down(p, GetTickCount64());
            else { hud.key_up(GetTickCount64()); save_hud(); }
            return false;
        }
        case WM_CHAR: case WM_MOUSEMOVE: { std::scoped_lock _{mtx}; if (m == WM_MOUSEMOVE && !wnd) wnd = h; return !hud.held && !(m == WM_CHAR && tab.down); }
        case WM_MOUSEWHEEL: { std::scoped_lock _{mtx}; return !hud.wheel(GET_WHEEL_DELTA_WPARAM(w)); }
        }
        const bool mouse_button = m >= WM_LBUTTONDOWN && m <= WM_MBUTTONDBLCLK;
        if (!mouse_button && m != WM_KILLFOCUS) return true;
        std::scoped_lock _{mtx};
        wnd = h;
        if (m == WM_KILLFOCUS) { hud.cancel(); save_hud(); tab.down = false; aiming = false; }
        POINT p{}; GetCursorPos(&p);
        return r.on_message(m, w, l, p, GetTickCount64());
    }

    void on_pre_engine_tick(API::UGameEngine*, float) override {
        std::string state;
        { std::scoped_lock _{mtx}; tick(); state = pointer; }
        // The script picks which pointer to show. Repeat now and then, in case the script has only just loaded.
        if (state != state_told || ++ticks_since_told > 60) {
            state_told = state; ticks_since_told = 0;
            API::get()->dispatch_lua_event("DarkDescentPointer", state);
        }
    }
    void tick() {
        UObj* pc = API::get()->get_player_controller(0);
        update_permissions(pc);
        if (const float s = hud.side_now(); s != side_applied) {
            side_applied = s;
            API::VR::set_mod_value("UI_X_Offset", s);
        }
        if (!wnd) return;
        const uint64_t now = GetTickCount64();
        POINT p{}; GetCursorPos(&p);
        if (lost(hud.held, hud_key, now, hud_key_lost)) { hud.cancel(); save_hud(); }
        const bool dragging = r.left.state == Router::State::Gesture || r.right.state == Router::State::Gesture || r.middle_down;
        if (!dragging && hud.mouse(p)) { SetCursorPos(hud.anchor.x, hud.anchor.y); p = hud.anchor; }
        const bool swapped = GetSystemMetrics(SM_SWAPBUTTON) != 0;
        auto held = [&](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
        r.check_lost(r.left, WM_LBUTTONUP, held(swapped ? VK_RBUTTON : VK_LBUTTON), now);
        r.check_lost(r.right, WM_RBUTTONUP, held(swapped ? VK_LBUTTON : VK_RBUTTON), now);
        const bool was = r.right.state == Router::State::Gesture;
        r.update(p, now);
        if (!was && r.right.state == Router::State::Gesture) once("rotate: started");
        if (tap_up_due && now >= tap_up_due) { tap_up_due = 0; send_key(WM_KEYUP); }
        if (lost(tab.down, swap_key, now, swap_key_lost)) tab.down = false;
        int dx = 0, dy = 0;
        if (r.take_pan(p, dx, dy) && pc) pan(pc, dx, dy);
        if (pc) update_pointer(pc, now);
    }

    void on_pre_calculate_stereo_view_offset(UEVR_StereoRenderingDeviceHandle, int, float w2m, UEVR_Vector3f*, UEVR_Rotatorf* rot, bool is_double) override {
        if (w2m > 1) world_to_meters = w2m;
        if (is_double) { saved.active = false; return; } // Unreal 5 only; this game is Unreal 4
        saved = hud.before(rot->pitch, rot->yaw, rot->roll);
    }
    void on_post_calculate_stereo_view_offset(UEVR_StereoRenderingDeviceHandle, int, float, UEVR_Vector3f*, UEVR_Rotatorf* rot, bool is_double) override {
        if (!is_double) Hud::after(saved, rot->pitch, rot->yaw, rot->roll);
    }

private:
    static thread_local Hud::Saved saved;
};
thread_local Hud::Saved DarkDescentInput::saved{};

static DarkDescentInput g_input;
