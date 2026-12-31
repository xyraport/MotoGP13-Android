#include <atomic>
#include <cstdint>

// XamInput* -- gamepad state. Backed by SDL3 when available; otherwise reports
// "no controller connected", which is a truthful answer the title handles.
#if __has_include(<ppc_recomp_shared.h>)
#include <sys/stat.h>
#include <ppc_recomp_shared.h>
#else
#include "../../ppc/ppc_recomp_shared.h"
#endif
#include "kernel.h"
#include "../guest.h"
#include "../log.h"
#include "../diagnostics.h"
#include "../console.h"
#include "../online/service.h"
#include "../player.h"
#include "../signin.h"
#include "../stutters.h"
#include "../gpu/vulkan/renderer.h"

#ifdef MGP13_ANDROID
#include "../android/android.h"
#include <algorithm>
#include <cstring>
#endif

#ifdef MGP13_USE_SDL
#include <SDL3/SDL.h>
#include <atomic>
#include <chrono>
#include <cmath>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>
#endif

#ifdef _WIN32
#include <windows.h>
#endif
#include "trace.h"

namespace
{
    // XINPUT_GAMEPAD, big-endian in guest memory.
    struct XInputGamepad
    {
        be16 buttons;
        uint8_t leftTrigger;
        uint8_t rightTrigger;
        be16 thumbLX, thumbLY, thumbRX, thumbRY;
    };
    struct XInputState
    {
        be32 packet;
        XInputGamepad gamepad;
    };
    struct XInputVibration { be16 left, right; };
    struct XInputCapabilities
    {
        uint8_t type, subType;
        be16 flags;
        XInputGamepad gamepad;
        XInputVibration vibration;
    };

#ifdef MGP13_USE_SDL
    std::once_flag g_sdlOnce;
    // The title reads the pads on its main thread and sets the motors from
    // whichever thread runs its rumble; both open and close pads here.
    std::mutex g_padLock;
    SDL_Gamepad* g_pads[4] = {};

    void EnsureSdl()
    {
        std::call_once(g_sdlOnce, []{
            if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
                LOGW("SDL gamepad init failed: %s", SDL_GetError());
        });
    }

    // What is plugged in, said whenever it changes: a controller the game does
    // not answer to is either not here at all, here as a joystick SDL has no
    // layout for, or one SDL was told to ignore.
    void SayDevices()
    {
        static std::string said = "?";
        int count = 0;
        SDL_JoystickID* ids = SDL_GetJoysticks(&count);
        std::string now;
        for (int i = 0; ids && i < count; i++)
        {
            const char* name = SDL_GetJoystickNameForID(ids[i]);
            char text[160];
            std::snprintf(text, sizeof text, "%s%s (%04X:%04X, %s)", i ? ", " : "", name ? name : "unnamed",
                          SDL_GetJoystickVendorForID(ids[i]), SDL_GetJoystickProductForID(ids[i]),
                          SDL_IsGamepad(ids[i]) ? "a gamepad" : "no gamepad layout known");
            now += text;
        }
        SDL_free(ids);
        if (now == said) return;
        said = now;
        if (now.empty()) LOGI("input: no controller is plugged in, as far as SDL sees");
        else LOGI("input: plugged in: %s", now.c_str());
        for (const char* hint : { SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES, SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT })
            if (const char* value = SDL_GetHint(hint); value && *value)
                LOGI("input: SDL is told %s=%s", hint, value);
    }

    SDL_Gamepad* PadFor(uint32_t user)
    {
        if (user >= 4) return nullptr;
        EnsureSdl();
        std::lock_guard lock(g_padLock);
        if (g_pads[user] && !SDL_GamepadConnected(g_pads[user]))
        {
            SDL_CloseGamepad(g_pads[user]);
            g_pads[user] = nullptr;
        }
        // Looked for once a second, not on every poll: the title polls all
        // four users every frame, and each look allocates the device list.
        static std::chrono::steady_clock::time_point lastLook[4];
        const auto now = std::chrono::steady_clock::now();
        if (!g_pads[user] && now - lastLook[user] >= std::chrono::seconds(1))
        {
            lastLook[user] = now;
            if (user == 0) SayDevices();
            int count = 0;
            SDL_JoystickID* ids = SDL_GetGamepads(&count);
            if (ids)
            {
                if (int(user) < count) g_pads[user] = SDL_OpenGamepad(ids[user]);
                SDL_free(ids);
            }
            if (g_pads[user])
            {
                const char* name = SDL_GetGamepadName(g_pads[user]);
                LOGI("input: controller %u is %s", user, name ? name : "unnamed");
            }
        }
        return g_pads[user];
    }

    constexpr uint16_t BTN_DPAD_UP=0x0001, BTN_DPAD_DOWN=0x0002, BTN_DPAD_LEFT=0x0004,
        BTN_DPAD_RIGHT=0x0008, BTN_START=0x0010, BTN_BACK=0x0020, BTN_LTHUMB=0x0040,
        BTN_RTHUMB=0x0080, BTN_LB=0x0100, BTN_RB=0x0200, BTN_A=0x1000, BTN_B=0x2000,
        BTN_X=0x4000, BTN_Y=0x8000;

    struct Named { const char* name; uint16_t bit; };
    constexpr Named kButtons[] = {
        { "up", BTN_DPAD_UP }, { "down", BTN_DPAD_DOWN }, { "left", BTN_DPAD_LEFT },
        { "right", BTN_DPAD_RIGHT }, { "start", BTN_START }, { "back", BTN_BACK },
        { "lthumb", BTN_LTHUMB }, { "rthumb", BTN_RTHUMB }, { "lb", BTN_LB },
        { "rb", BTN_RB }, { "a", BTN_A }, { "b", BTN_B }, { "x", BTN_X }, { "y", BTN_Y },
        { "guide", signin::kGuide },
    };

    // The keyboard, for when there is no controller. Only useful with the window
    // open, since that is what gives SDL a focused surface to read keys from.
    struct Key { SDL_Scancode code; uint16_t bit; };
    constexpr Key kKeys[] = {
        { SDL_SCANCODE_RETURN, BTN_START },   { SDL_SCANCODE_ESCAPE, BTN_BACK },
        { SDL_SCANCODE_TAB, BTN_BACK },       { SDL_SCANCODE_BACKSPACE, BTN_BACK },
        { SDL_SCANCODE_UP, BTN_DPAD_UP },     { SDL_SCANCODE_DOWN, BTN_DPAD_DOWN },
        { SDL_SCANCODE_LEFT, BTN_DPAD_LEFT }, { SDL_SCANCODE_RIGHT, BTN_DPAD_RIGHT },
        // Standard PC bindings
        { SDL_SCANCODE_SPACE, BTN_A },        { SDL_SCANCODE_Z, BTN_A },
        { SDL_SCANCODE_C, BTN_B },            { SDL_SCANCODE_LCTRL, BTN_B }, { SDL_SCANCODE_X, BTN_B },
        { SDL_SCANCODE_R, BTN_X },            { SDL_SCANCODE_F, BTN_X },
        { SDL_SCANCODE_1, BTN_Y },            { SDL_SCANCODE_2, BTN_Y },     { SDL_SCANCODE_V, BTN_RTHUMB },
        { SDL_SCANCODE_LSHIFT, BTN_LTHUMB },
        { SDL_SCANCODE_Q, BTN_LB },           { SDL_SCANCODE_4, BTN_LB },
        { SDL_SCANCODE_G, BTN_RB },           { SDL_SCANCODE_E, BTN_RB },
    };

    uint16_t KeyboardButtons()
    {
        if (!SDL_WasInit(SDL_INIT_VIDEO)) return 0;
        const bool* keys = SDL_GetKeyboardState(nullptr);
        if (!keys) return 0;
        uint16_t buttons = 0;
        for (const Key& key : kKeys)
            if (keys[key.code]) buttons |= key.bit;
        return buttons;
    }

    void KeyboardMoveAxes(int16_t& lx, int16_t& ly)
    {
        if (!SDL_WasInit(SDL_INIT_VIDEO)) return;
        const bool* keys = SDL_GetKeyboardState(nullptr);
        if (!keys) return;
        int x = 0, y = 0;
        if (keys[SDL_SCANCODE_W]) y += 32767;
        if (keys[SDL_SCANCODE_S]) y -= 32767;
        if (keys[SDL_SCANCODE_D]) x += 32767;
        if (keys[SDL_SCANCODE_A]) x -= 32767;
        if (x != 0) lx = int16_t(x);
        if (y != 0) ly = int16_t(y);
    }

    uint16_t MouseInputs(uint8_t triggers[2], int16_t& rx, int16_t& ry)
    {
        if (!SDL_WasInit(SDL_INIT_VIDEO)) return 0;
        float dx = 0.0f, dy = 0.0f;
        const SDL_MouseButtonFlags mouse = SDL_GetRelativeMouseState(&dx, &dy);
        uint16_t b = 0;
        if (mouse & SDL_BUTTON_LMASK) triggers[1] = 255;
        if (mouse & SDL_BUTTON_RMASK) triggers[0] = 255;
        if (mouse & SDL_BUTTON_MMASK) b |= BTN_RTHUMB;

        if (std::abs(dx) > 0.01f || std::abs(dy) > 0.01f)
        {
            const float sens = 3000.0f;
            rx = int16_t(std::clamp(dx * sens, -32768.0f, 32767.0f));
            ry = int16_t(std::clamp(-dy * sens, -32768.0f, 32767.0f));
        }
        return b;
    }

    // MGP13_INPUT_SCRIPT="2.5:start,6:a" presses buttons at fixed times, so a title
    // can be driven to a screen without a hand on the controller, and a bring-up
    // run reproduces the same path twice.
    //
    // An entry may name `lt` or `rt` for a trigger rather than a button, or a
    // stick direction -- `lx+ lx- ly+ ly- rx+ rx- ry+ ry-` -- and may carry a
    // third field giving how long to hold it: "40:lt:25" aims down the sights for
    // twenty-five seconds. Some of what the renderer does only happens while a
    // trigger is held -- MW2 turns its depth of field on when the player aims --
    // and some screens only respond to a stick: the first-boot brightness screen
    // will not accept anything until the slider has been moved, so a run that
    // only presses buttons sits on it forever. A name ending in `@2`, `@3` or
    // `@4` is that player's controller, which the script then stands in for:
    // "5:a@2" is the second player's A.
    // `bit` names a button; the trigger and stick pseudo-names set `trigger` or
    // `axis` instead, and `held` is how long the press lasts.
    struct Press
    {
        double at; uint16_t bit; int trigger = -1; double held = 0.2;
        int axis = -1; int16_t value = 0; uint32_t user = 0;
    };
    std::vector<Press> g_script;
    uint8_t g_scriptTriggers[4][2]{};
    int16_t g_scriptAxes[4][4]{};
    bool g_scriptAxisHeld[4][4]{};
    bool g_scripted[4]{};   // the script presses something on this controller

    // "lx+" is the left stick's X pushed fully one way, "ly-" the other.
    bool NamedAxis(const std::string& name, int& axis, int16_t& value)
    {
        if (name.size() != 3 || (name[2] != '+' && name[2] != '-')) return false;
        const int stick = name[0] == 'l' ? 0 : name[0] == 'r' ? 2 : -1;
        const int which = name[1] == 'x' ? 0 : name[1] == 'y' ? 1 : -1;
        if (stick < 0 || which < 0) return false;
        axis = stick + which;
        value = name[2] == '+' ? int16_t(32767) : int16_t(-32768);
        return true;
    }
    std::once_flag g_scriptOnce;
    std::chrono::steady_clock::time_point g_scriptStart;

    uint16_t ScriptedButtons(uint32_t user)
    {
        if constexpr (!diag::kOn) return 0;
        std::call_once(g_scriptOnce, [] {
            g_scriptStart = std::chrono::steady_clock::now();
            const char* text = diag::Text("MGP13_INPUT_SCRIPT");
            if (!text) return;
            for (const char* at = text; *at; )
            {
                const char* comma = std::strchr(at, ',');
                std::string entry(at, comma ? comma - at : std::strlen(at));
                const size_t colon = entry.find(':');
                if (colon != std::string::npos)
                {
                    const double when = std::atof(entry.substr(0, colon).c_str());
                    std::string name = entry.substr(colon + 1);
                    double held = 0.2;
                    const size_t second = name.find(':');
                    if (second != std::string::npos)
                    {
                        held = std::atof(name.substr(second + 1).c_str());
                        if (held <= 0.0) held = 0.2;
                        name = name.substr(0, second);
                    }
                    uint32_t user = 0;
                    if (name.size() > 2 && name[name.size() - 2] == '@')
                    {
                        user = uint32_t(name.back() - '1') & 3;
                        name.resize(name.size() - 2);
                    }
                    const size_t before = g_script.size();
                    int axis = -1; int16_t value = 0;
                    if (name == "lt" || name == "rt")
                        g_script.push_back({ when, 0, name == "lt" ? 0 : 1, held });
                    else if (NamedAxis(name, axis, value))
                        g_script.push_back({ when, 0, -1, held, axis, value });
                    else
                        for (const Named& button : kButtons)
                            if (name == button.name)
                                g_script.push_back({ when, button.bit, -1, held });
                    for (size_t i = before; i < g_script.size(); i++) g_script[i].user = user;
                    if (g_script.size() > before) g_scripted[user] = true;
                }
                if (!comma) break;
                at = comma + 1;
            }
            static const char* kAxisNames[4] = { "left stick X", "left stick Y",
                                                 "right stick X", "right stick Y" };
            for (const Press& press : g_script)
                LOGI("input: controller %u, scripted %s at %.2f s for %.2f s (%04X)", press.user,
                     press.axis >= 0 ? kAxisNames[press.axis]
                                     : press.trigger < 0 ? "press"
                                     : press.trigger ? "right trigger" : "left trigger",
                     press.at, press.held, press.bit);
        });
        g_scriptTriggers[user][0] = g_scriptTriggers[user][1] = 0;
        for (int i = 0; i < 4; i++) { g_scriptAxes[user][i] = 0; g_scriptAxisHeld[user][i] = false; }
        if (!g_scripted[user]) return 0;

        // A press lasts long enough for a title polling at 60 Hz to see it and
        // short enough not to repeat, unless the entry asked to hold it.
        const double now = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - g_scriptStart).count();
        uint16_t buttons = 0;
        for (const Press& press : g_script)
        {
            if (press.user != user || now < press.at || now >= press.at + press.held) continue;
            if (press.axis >= 0)
            {
                g_scriptAxes[user][press.axis] = press.value;
                g_scriptAxisHeld[user][press.axis] = true;
            }
            else if (press.trigger < 0) buttons |= press.bit;
            else                        g_scriptTriggers[user][press.trigger] = 255;
        }
        return buttons;
    }

    // A scripted stick entry moves nothing on its own, so a run with no pad
    // attached still has to take the path that applies it.
    bool ScriptedAxesHeld(uint32_t user)
    {
        for (bool held : g_scriptAxisHeld[user]) if (held) return true;
        return false;
    }

#endif  // MGP13_USE_SDL

    // The packet number tells the title whether anything has changed since it
    // last looked. Incrementing it every poll says "changed" sixty times a second.
    struct Latch { uint32_t packet = 0; uint16_t buttons = 0; uint8_t triggers[2]{}; int16_t axes[4]{}; };
    Latch g_latch[4];
}

PPC_FUNC(__imp__XamInputGetState)
{
    // The title polls input once a frame from its main thread, which makes this
    // the cheapest place to hand the engine a scripted console command.
    online::Frame();
    console::Pump(ctx, base);

    uint32_t user  = ctx.r3.u32;
    uint32_t sAddr = ctx.r5.u32;
    auto* out = GuestPtr<XInputState>(sAddr);
    if (!out) { ctx.r3.u64 = X_ERROR_DEVICE_NOT_CONNECTED; return; }

#ifdef MGP13_ANDROID
    // A virtual pad from a file, for testing (tools/pad.sh): files/pad holds a
    // line per controller, `user buttons lx ly rx ry lt rt` (buttons in hex,
    // XInput bits; sticks -32768..32767; triggers 0..255), and is read again
    // whenever it changes. A user listed there is connected -- user 1 is a
    // second controller, for the other team -- and its state is added to what
    // the touch controls and any real pad say.
    {
        struct Virtual { bool on = false; uint16_t buttons = 0; int16_t axes[4]{}; uint8_t triggers[2]{}; };
        static Virtual pads[4];
        static std::chrono::steady_clock::time_point checked;
        static time_t seenTime = 0;
        static off_t seenSize = -1;
        const auto now = std::chrono::steady_clock::now();
        if (now - checked > std::chrono::milliseconds(30))
        {
            checked = now;
            static const std::string path = android::GetPaths().external + "/pad";
            struct stat info{};
            if (stat(path.c_str(), &info) != 0)
            {
                if (seenSize != -1) for (Virtual& v : pads) v = Virtual{};
                seenSize = -1;
            }
            else if (info.st_mtime != seenTime || info.st_size != seenSize ||
                     info.st_mtim.tv_nsec != 0)
            {
                seenTime = info.st_mtime; seenSize = info.st_size;
                for (Virtual& v : pads) v = Virtual{};
                if (FILE* f = std::fopen(path.c_str(), "r"))
                {
                    unsigned u, b; int lx, ly, rx, ry, lt, rt;
                    while (std::fscanf(f, "%u %x %d %d %d %d %d %d", &u, &b, &lx, &ly, &rx, &ry, &lt, &rt) == 8)
                        if (u < 4)
                            pads[u] = { true, uint16_t(b), { int16_t(lx), int16_t(ly), int16_t(rx), int16_t(ry) },
                                        { uint8_t(lt), uint8_t(rt) } };
                    std::fclose(f);
                }
            }
        }
        if (user < 4 && pads[user].on)
        {
            android::input::Pad real;
            const bool connected = android::input::Poll(user, real);
            const Virtual& v = pads[user];
            const uint16_t buttons = uint16_t((connected ? real.buttons : 0) | v.buttons);
            int16_t axes[4] = { v.axes[0] ? v.axes[0] : (connected ? real.leftX : int16_t(0)),
                                v.axes[1] ? v.axes[1] : (connected ? real.leftY : int16_t(0)),
                                v.axes[2] ? v.axes[2] : (connected ? real.rightX : int16_t(0)),
                                v.axes[3] ? v.axes[3] : (connected ? real.rightY : int16_t(0)) };
            uint8_t triggers[2] = { std::max(v.triggers[0], connected ? real.leftTrigger : uint8_t(0)),
                                    std::max(v.triggers[1], connected ? real.rightTrigger : uint8_t(0)) };
            Latch& latch = g_latch[user & 3];
            if (latch.buttons != buttons || std::memcmp(latch.triggers, triggers, 2) ||
                std::memcmp(latch.axes, axes, sizeof axes))
            {
                latch.packet++;
                latch.buttons = buttons;
                std::memcpy(latch.triggers, triggers, 2);
                std::memcpy(latch.axes, axes, sizeof axes);
            }
            out->packet = latch.packet;
            out->gamepad.buttons = buttons;
            
            out->gamepad.leftTrigger = triggers[0];
            out->gamepad.rightTrigger = triggers[1];
            out->gamepad.thumbLX = uint16_t(axes[0]);
            out->gamepad.thumbLY = uint16_t(axes[1]);
            out->gamepad.thumbRX = uint16_t(axes[2]);
            out->gamepad.thumbRY = uint16_t(axes[3]);
            ctx.r3.u64 = X_ERROR_SUCCESS;
            return;
        }
    }
    // The touch controls and any physical pad, merged by the Android layer.
    // User 0 always answers: the on-screen pad stands in for a controller,
    // and a title told there is none on user 0 stops on its "please
    // reconnect the controller" screen and waits there.
    {
        android::input::Pad pad;
        if (!android::input::Poll(user, pad))
        {
            *out = XInputState{};
            ctx.r3.u64 = X_ERROR_DEVICE_NOT_CONNECTED;
            return;
        }
        int16_t axes[4] = { pad.leftX, pad.leftY, pad.rightX, pad.rightY };
        uint8_t triggers[2] = { pad.leftTrigger, pad.rightTrigger };
        if (user == 0)
        {
            // The same hand-off the desktop build makes: what the player did
            // is seen first, then the autopilot may add to it.
            player::SawPad(pad.buttons, triggers[1]);
            player::Press press = player::Press::None;
            if (player::Steer(axes, press))
                switch (press)
                {
                case player::Press::A:    pad.buttons |= 0x1000; break;
                case player::Press::Up:   pad.buttons |= 0x0001; break;
                case player::Press::Left: pad.buttons |= 0x0004; break;
                case player::Press::Fire: triggers[1] = 255; break;
                case player::Press::None: break;
                }
        }

        Latch& latch = g_latch[user & 3];
        {
            static uint32_t polls278 = 0; static uint16_t last278 = 0; static int said278 = 0;
            if (user == 0)
            {
                ++polls278;
        { void raw280_tick(unsigned, unsigned, unsigned); raw280_tick(pad.buttons, last278, polls278); }
                if (pad.buttons != last278 && said278 < 600)
                {
                    said278++; last278 = pad.buttons;
                }
            }
        }

        const bool changed = latch.buttons != pad.buttons ||
                             std::memcmp(latch.triggers, triggers, sizeof triggers) != 0 ||
                             std::memcmp(latch.axes, axes, sizeof axes) != 0;
        if (changed)
        {
            latch.packet++;
            latch.buttons = pad.buttons;
            std::memcpy(latch.triggers, triggers, sizeof triggers);
            std::memcpy(latch.axes, axes, sizeof axes);
        }

        out->packet               = latch.packet;
        out->gamepad.buttons      = pad.buttons;
        out->gamepad.leftTrigger  = triggers[0];
        out->gamepad.rightTrigger = triggers[1];
        out->gamepad.thumbLX      = uint16_t(axes[0]);
        out->gamepad.thumbLY      = uint16_t(axes[1]);
        out->gamepad.thumbRX      = uint16_t(axes[2]);
        out->gamepad.thumbRY      = uint16_t(axes[3]);
        ctx.r3.u64 = X_ERROR_SUCCESS;
        return;
    }
#endif

#ifdef MGP13_USE_SDL
    if (user >= 4) { *out = XInputState{}; ctx.r3.u64 = X_ERROR_DEVICE_NOT_CONNECTED; return; }
    SDL_Gamepad* pad = PadFor(user);
    const uint16_t elsewhere = uint16_t((user == 0 ? KeyboardButtons() : 0) | ScriptedButtons(user));
    if (user == 0 || pad || elsewhere || (user ? g_scripted[user] : ScriptedAxesHeld(0) || player::Wanted()))
    {

        if (pad) SDL_UpdateGamepads();
        uint16_t b = elsewhere;
        auto down = [&](SDL_GamepadButton x){ return pad && SDL_GetGamepadButton(pad, x); };
        if (down(SDL_GAMEPAD_BUTTON_DPAD_UP))        b |= BTN_DPAD_UP;
        if (down(SDL_GAMEPAD_BUTTON_DPAD_DOWN))      b |= BTN_DPAD_DOWN;
        if (down(SDL_GAMEPAD_BUTTON_DPAD_LEFT))      b |= BTN_DPAD_LEFT;
        if (down(SDL_GAMEPAD_BUTTON_DPAD_RIGHT))     b |= BTN_DPAD_RIGHT;
        if (down(SDL_GAMEPAD_BUTTON_START))          b |= BTN_START;
        if (down(SDL_GAMEPAD_BUTTON_BACK))           b |= BTN_BACK;
        if (down(SDL_GAMEPAD_BUTTON_LEFT_STICK))     b |= BTN_LTHUMB;
        if (down(SDL_GAMEPAD_BUTTON_RIGHT_STICK))    b |= BTN_RTHUMB;
        if (down(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER))  b |= BTN_LB;
        if (down(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) b |= BTN_RB;
        if (down(SDL_GAMEPAD_BUTTON_SOUTH))          b |= BTN_A;
        if (down(SDL_GAMEPAD_BUTTON_EAST))           b |= BTN_B;
        if (down(SDL_GAMEPAD_BUTTON_WEST))           b |= BTN_X;
        if (down(SDL_GAMEPAD_BUTTON_NORTH))          b |= BTN_Y;

        // A flash hunt (MGP13_FLASH_HUNT, tools/flash_hunt.sh) takes the pad's Y
        // as its mark, because reaching for F7 mid-fight is not going to
        // happen. The title does not see it: Y switches weapon, and the
        // switch would change the very frames the mark keeps. A stutter hunt
        // (MGP13_STUTTERS) marks a hitch with it the same way.
        static const bool hunting = diag::Flag("MGP13_FLASH_HUNT") || stutters::On();
        if (hunting && user == 0 && pad)
        {
            static bool wasDown = false;
            const bool isDown = down(SDL_GAMEPAD_BUTTON_NORTH);
            if (isDown && !wasDown)
            {
                if (stutters::On()) stutters::Mark("pad Y");
                else vk::renderer::FlashSeen("pad Y");
            }
            wasDown = isDown;
            b &= uint16_t(~BTN_Y);
        }

        auto axis = [&](SDL_GamepadAxis a){ return pad ? SDL_GetGamepadAxis(pad, a) : int16_t(0); };
        uint8_t triggers[2] = {
            uint8_t(std::max<int>(axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER) >> 7,
                                  g_scriptTriggers[user][0])),
            uint8_t(std::max<int>(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) >> 7,
                                  g_scriptTriggers[user][1])) };
        // The guest's Y axes point up; SDL's point down.
        int16_t axes[4] = { axis(SDL_GAMEPAD_AXIS_LEFTX),
                            int16_t(-1 - axis(SDL_GAMEPAD_AXIS_LEFTY)),
                            axis(SDL_GAMEPAD_AXIS_RIGHTX),
                            int16_t(-1 - axis(SDL_GAMEPAD_AXIS_RIGHTY)) };
        if (user == 0)
        {
            KeyboardMoveAxes(axes[0], axes[1]);
            b |= MouseInputs(triggers, axes[2], axes[3]);
#ifdef _WIN32
            auto isDown = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
            if (isDown(VK_RETURN))                      b |= BTN_START;
            if (isDown(VK_ESCAPE))                      b |= BTN_BACK;
            if (isDown(VK_TAB) || isDown(VK_BACK))      b |= BTN_BACK;
            if (isDown(VK_UP))                          b |= BTN_DPAD_UP;
            if (isDown(VK_DOWN))                        b |= BTN_DPAD_DOWN;
            if (isDown(VK_LEFT))                        b |= BTN_DPAD_LEFT;
            if (isDown(VK_RIGHT))                       b |= BTN_DPAD_RIGHT;

            if (isDown(VK_SPACE) || isDown('Z') || isDown(VK_RETURN)) b |= BTN_A;
            if (isDown('C') || isDown(VK_CONTROL) || isDown('X'))      b |= BTN_B;
            if (isDown('R') || isDown('F'))                           b |= BTN_X;
            if (isDown('1') || isDown('2') || isDown('Y'))            b |= BTN_Y;

            if (isDown('Q') || isDown('4'))                           b |= BTN_LB;
            if (isDown('G') || isDown('E'))                           b |= BTN_RB;

            if (isDown(VK_SHIFT))                                     b |= BTN_LTHUMB;
            if (isDown('V') || isDown(VK_MBUTTON))                    b |= BTN_RTHUMB;

            if (isDown(VK_LBUTTON)) triggers[1] = 255;
            if (isDown(VK_RBUTTON)) triggers[0] = 255;

            if (isDown('W')) { axes[1] = 32767;  b |= BTN_DPAD_UP; }
            if (isDown('S')) { axes[1] = -32768; b |= BTN_DPAD_DOWN; }
            if (isDown('D')) { axes[0] = 32767;  b |= BTN_DPAD_RIGHT; }
            if (isDown('A')) { axes[0] = -32768; b |= BTN_DPAD_LEFT; }
#endif
            if (axes[1] > 16000) b |= BTN_DPAD_UP;
            else if (axes[1] < -16000) b |= BTN_DPAD_DOWN;
            if (axes[0] > 16000) b |= BTN_DPAD_RIGHT;
            else if (axes[0] < -16000) b |= BTN_DPAD_LEFT;

            // What a person did, before the autopilot adds to it: a recorded
            // route keeps the presses (MGP13_RECORD_PATH), and every shot is logged.
            player::SawPad(b, triggers[1]);
            player::Press press = player::Press::None;
            if (player::Steer(axes, press))
                switch (press)
                {
                case player::Press::A:    b |= BTN_A; break;
                case player::Press::Up:   b |= BTN_DPAD_UP; break;
                case player::Press::Left: b |= BTN_DPAD_LEFT; break;
                case player::Press::Fire: triggers[1] = 255; break;
                case player::Press::None: break;
                }
        }
        // A scripted stick entry overrides the pad and the autopilot while it is
        // held: a script that says where to look means it.
        for (int i = 0; i < 4; i++) if (g_scriptAxisHeld[user][i]) axes[i] = g_scriptAxes[user][i];

        // The sign-in screen takes the controllers while it is open, the left
        // stick moving through it as the d-pad does.
        // The Guide button opens it, or Back and Start together where the
        // system keeps that button for itself.
        const uint16_t stick = axes[1] > 16000 ? BTN_DPAD_UP : axes[1] < -16000 ? BTN_DPAD_DOWN : uint16_t(0);
        const bool guide = down(SDL_GAMEPAD_BUTTON_GUIDE) || (b & (BTN_BACK | BTN_START)) == (BTN_BACK | BTN_START);
        const bool taken = signin::Input(user, uint16_t(b | stick | (guide ? signin::kGuide : 0)));
        b &= uint16_t(~signin::kGuide);
        if (taken)
        {
            b = 0;
            triggers[0] = triggers[1] = 0;
            axes[0] = axes[1] = axes[2] = axes[3] = 0;
        }

        Latch& latch = g_latch[user];
        const bool changed = latch.buttons != b ||
                             std::memcmp(latch.triggers, triggers, sizeof triggers) != 0 ||
                             std::memcmp(latch.axes, axes, sizeof axes) != 0;
        if (changed)
        {
            latch.packet++;
            latch.buttons = b;
            std::memcpy(latch.triggers, triggers, sizeof triggers);
            std::memcpy(latch.axes, axes, sizeof axes);
        }

        out->packet                = latch.packet;
        out->gamepad.buttons       = b;
        out->gamepad.leftTrigger   = triggers[0];
        out->gamepad.rightTrigger  = triggers[1];
        out->gamepad.thumbLX       = uint16_t(axes[0]);
        out->gamepad.thumbLY       = uint16_t(axes[1]);
        out->gamepad.thumbRX       = uint16_t(axes[2]);
        out->gamepad.thumbRY       = uint16_t(axes[3]);
        ctx.r3.u64 = X_ERROR_SUCCESS;
        return;
    }
#else
    (void)user;
#endif
    *out = XInputState{};
    ctx.r3.u64 = X_ERROR_DEVICE_NOT_CONNECTED;
}

PPC_FUNC(__imp__XamInputGetCapabilities)
{
    uint32_t user = ctx.r3.u32;
    auto* caps = GuestPtr<XInputCapabilities>(ctx.r5.u32);
    if (!caps) { ctx.r3.u64 = X_ERROR_DEVICE_NOT_CONNECTED; return; }
#ifdef MGP13_ANDROID
    // A controller listed in files/pad (the virtual pad in XamInputGetState).
    bool listed = false;
    if (FILE* f = std::fopen((android::GetPaths().external + "/pad").c_str(), "r"))
    {
        unsigned u, b; int lx, ly, rx, ry, lt, rt;
        while (std::fscanf(f, "%u %x %d %d %d %d %d %d", &u, &b, &lx, &ly, &rx, &ry, &lt, &rt) == 8)
            if (u == user) listed = true;
        std::fclose(f);
    }
    if (listed || android::input::Connected(user))
    {
        *caps = XInputCapabilities{};
        caps->type = 1;      // XINPUT_DEVTYPE_GAMEPAD
        caps->subType = 1;   // XINPUT_DEVSUBTYPE_GAMEPAD
        caps->gamepad.buttons = 0xF3FF;
        caps->gamepad.leftTrigger = caps->gamepad.rightTrigger = 0xFF;
        caps->gamepad.thumbLX = caps->gamepad.thumbLY = uint16_t(0xFFFF);
        caps->gamepad.thumbRX = caps->gamepad.thumbRY = uint16_t(0xFFFF);
        caps->vibration.left = caps->vibration.right = uint16_t(0xFFFF);
        ctx.r3.u64 = X_ERROR_SUCCESS;
        return;
    }
    *caps = XInputCapabilities{};
    ctx.r3.u64 = X_ERROR_DEVICE_NOT_CONNECTED;
    return;
#endif
#ifdef MGP13_USE_SDL
    if (user == 0 || PadFor(user) || (user < 4 && g_scripted[user]) || player::Wanted())
    {
        // What a wired 360 pad reports: every control it has at full range,
        // and both motors.
        *caps = XInputCapabilities{};
        caps->type = 1;      // XINPUT_DEVTYPE_GAMEPAD
        caps->subType = 1;   // XINPUT_DEVSUBTYPE_GAMEPAD
        caps->gamepad.buttons = 0xF3FF;
        caps->gamepad.leftTrigger = caps->gamepad.rightTrigger = 0xFF;
        caps->gamepad.thumbLX = caps->gamepad.thumbLY = uint16_t(0xFFFF);
        caps->gamepad.thumbRX = caps->gamepad.thumbRY = uint16_t(0xFFFF);
        caps->vibration.left = caps->vibration.right = uint16_t(0xFFFF);
        ctx.r3.u64 = X_ERROR_SUCCESS;
        return;
    }
#else
    (void)user;
#endif
    *caps = XInputCapabilities{};
    ctx.r3.u64 = X_ERROR_DEVICE_NOT_CONNECTED;
}

// XamInputSetState(user, flags, vibration): the left motor is the heavy, low
// frequency one, as SDL's first argument is. A 360 motor keeps its speed until
// the next call, so the rumble is given SDL's longest duration rather than
// none: with none, SDL also stops resending it to pads that let a rumble lapse.
PPC_FUNC(__imp__XamInputSetState)
{
    const uint32_t user = ctx.r3.u32;
    if (user >= 4) { ctx.r3.u64 = X_ERROR_DEVICE_NOT_CONNECTED; return; }
    auto* v = GuestPtr<XInputVibration>(ctx.r5.u32);
    if (!v) { ctx.r3.u64 = X_ERROR_BAD_ARGUMENTS; return; }
#ifdef MGP13_ANDROID
    // The phone's vibrator, or a pad that has motors of its own: the app
    // decides which, and whether the player wanted either.
    android::input::Rumble(user, v->left, v->right);
    ctx.r3.u64 = X_ERROR_SUCCESS;
    return;
#endif
#ifdef MGP13_USE_SDL
    if (SDL_Gamepad* pad = PadFor(user))
    {
        std::lock_guard lock(g_padLock);
        if (g_pads[user] == pad)
        {
            const uint16_t left = v->left, right = v->right;
            const bool ok = SDL_RumbleGamepad(pad, left, right, 0xFFFF);
            // Said once per pad: the first rumble, or that the pad has none.
            static bool told[4];
            if ((left || right || !ok) && !told[user])
            {
                told[user] = true;
                if (ok) LOGI("input: controller %u rumbles (%04X, %04X)", user, left, right);
                else    LOGW("input: controller %u cannot rumble: %s", user, SDL_GetError());
            }
            ctx.r3.u64 = X_ERROR_SUCCESS;
            return;
        }
    }
#endif
    ctx.r3.u64 = X_ERROR_DEVICE_NOT_CONNECTED;
}

#ifdef MGP13_ANDROID
#include <cstdio>
#include <mutex>
extern "C" { volatile unsigned raw279_epoch = 0; }
namespace { FILE* g_file280 = nullptr; std::mutex g_lock280; unsigned g_lines280 = 0; }

// Odd epochs are the second or so after a press, even ones the time between presses.
extern "C" void raw284_hit(const char*);
extern "C" void raw279_hit(const char* tag, const char* name, unsigned prev, unsigned now)
{
    raw284_hit(name); return;
    if (!(now & 1) || prev == now - 1) return;
    std::lock_guard<std::mutex> l(g_lock280);
    if (!g_file280 || g_lines280 >= 40000) return;
    g_lines280++;
    std::fprintf(g_file280, "%u %s %s\n", now / 2, tag, name);
}

void raw280_tick(unsigned buttons, unsigned last, unsigned poll)
{
    static unsigned start = 0, end = 0;
    const unsigned e = raw279_epoch;
    if (e == 0) { raw279_epoch = 2; end = poll; return; }
    std::lock_guard<std::mutex> l(g_lock280);
    if (e & 1)
    {
        if (poll - start >= 10) { raw279_epoch = e + 1; end = poll; if (g_file280) std::fflush(g_file280); }
        return;
    }
    if (buttons && !last && poll - end >= 10)
    {
        if (!g_file280) g_file280 = std::fopen((android::GetPaths().external + "/trace280.txt").c_str(), "w");
        if (g_file280) std::fprintf(g_file280, "== press %u buttons %04X poll %u\n", (e + 1) / 2, buttons, poll);
        start = poll;
        raw279_epoch = e + 1;
    }
}
#endif
#ifdef MGP13_ANDROID
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
extern "C" void raw284_arm(const char*, const unsigned char*, unsigned);
extern "C" void raw284_end();
namespace raw283 {
std::mutex lock;
FILE* file = nullptr;
unsigned lines = 0, cmds = 0, queue = 0, runs = 0, lastSig = 0, lastExec = 0, lastHandler = 0;

bool ok(unsigned a) { return a >= 0x10000u && a < 0xFFFF0000u; }
unsigned u8(const uint8_t* b, unsigned a) { return ok(a) ? b[a] : 0u; }
unsigned u32(const uint8_t* b, unsigned a) { uint32_t v = 0; if (ok(a)) std::memcpy(&v, b + a, 4); return __builtin_bswap32(v); }
void str(const uint8_t* b, unsigned a, char* out, unsigned n)
{
    unsigned i = 0;
    if (ok(a)) for (; i + 1 < n; i++) { const char c = char(b[a + i]); if (!c) break; out[i] = (c >= 32 && c < 127) ? c : '.'; }
    out[i] = 0;
}
void line(const char* fmt, ...)
{
    if (lines >= 4000) return;
    if (!file) file = std::fopen((android::GetPaths().external + "/log283.txt").c_str(), "w");
    if (!file) return;
    lines++;
    va_list ap; va_start(ap, fmt); std::vfprintf(file, fmt, ap); va_end(ap);
    std::fputc('\n', file); std::fflush(file);
}
unsigned signature(const uint8_t* b)
{
    if (!queue) return 0;
    const unsigned ui = u32(b, u32(b, queue + 1124) + 72);
    unsigned s = 2166136261u;
    auto mix = [&s](unsigned v) { s = (s ^ v) * 16777619u; };
    mix(u8(b, queue + 1120)); mix(u32(b, queue + 1128)); mix(u8(b, ui + 100)); mix(u8(b, ui + 102)); mix(u8(b, ui + 103));
    for (unsigned i = 0; i < 20; i++) { const unsigned p = queue + i * 56; mix(u8(b, p + 48)); if (u8(b, p + 48)) mix(u32(b, p + 52)); }
    return s;
}
void dump(const uint8_t* b, const char* tag)
{
    if (!queue) { line("RAW283 %s antrian belum ada", tag); return; }
    const unsigned owner = u32(b, queue + 1124), ui = u32(b, owner + 72), h = u32(b, owner + 84), alt = u32(b, queue + 1132);
    line("RAW283 %s proses=%u count=%u cur=%d ui %u/%u/%u h=%08X alt=%08X", tag, runs, u8(b, queue + 1120),
         int(u32(b, queue + 1128)), u8(b, ui + 100), u8(b, ui + 102), u8(b, ui + 103), h, alt);
    for (unsigned i = 0; i < 20; i++)
    {
        const unsigned p = queue + i * 56;
        if (!u8(b, p + 48)) continue;
        char name[33]; str(b, p, name, sizeof name);
        line("RAW283   slot %u \"%s\" prio=%u state=%d param=%08X", i, name, u32(b, p + 32), int(u32(b, p + 52)), u32(b, p + 36));
    }
    if (h != lastHandler)
    {
        lastHandler = h;
        const unsigned hv = u32(b, h), av = u32(b, alt);
        line("RAW283   fungsi h: f88=%08X f92=%08X f96=%08X alt: f4=%08X f8=%08X",
             u32(b, hv + 88), u32(b, hv + 92), u32(b, hv + 96), u32(b, av + 4), u32(b, av + 8));
    }
}
}

extern "C" void raw283_hook(int id, unsigned r3, unsigned r4, unsigned r5, unsigned r6, unsigned char* base, int leave)
{
    using namespace raw283;
    std::lock_guard<std::mutex> l(lock);
    if (id == 1) // sub_83072468: add to queue
    {
        if (leave) { dump(base, "PUSH-END"); raw284_end(); return; }
        queue = r3;
        char name[33]; str(base, r4, name, sizeof name);
        line("RAW283 PUSH \"%s\" prio=%u param=%08X", name, r5, r6); raw284_arm(name, base, r3);
    }
    else if (id == 2) // sub_8308C9D0: queue processor
    {
        if (!leave) { queue = r3; runs++; return; }
        const unsigned s = signature(base);
        if (s != lastSig || runs % 900 == 0) { lastSig = s; dump(base, "PROSES"); }
    }
    else if (id == 3) // sub_830833D8: command string sent by the menu
    {
        if (leave) { if (signature(base) != lastSig) { lastSig = signature(base); dump(base, "CMD-END"); } return; }
        char text[96]; str(base, r4, text, sizeof text);
        if (cmds++ < 800) line("RAW283 CMD \"%s\"", text);
    }
    else if (id == 4) // sub_83091EA8: runs the current queue item
    {
        if (!leave) return;
        const unsigned q = u32(base, r3 + 76), cur = u32(base, q + 1128), h = u32(base, r3 + 84);
        const unsigned s = cur * 31u + h + q * 7u + u8(base, r3 + 39);
        if (s != lastExec) { lastExec = s; line("RAW283 EXEC obj=%08X q=%08X cur=%d h=%08X f39=%u", r3, q, int(cur), h, u8(base, r3 + 39)); }
    }
    else if (id >= 5 && !leave) // menu input handlers: they ignore buttons while ui+102 or ui+103 is set
    {
        static unsigned inputs = 0;
        if (inputs >= 600) return;
        inputs++;
        const char* fn = id == 5 ? "82F80BB0" : id == 6 ? "82F86B80" : id == 7 ? "82F8AAB8" : "82FA5620";
        const unsigned ui = u32(base, u32(base, u32(base, r3 + 36) + 16) + 72);
        line("RAW283 INPUT %s obj=%08X ev=%u,%u ui=%08X 102=%u 103=%u", fn, r3, u8(base, r4), u8(base, r4 + 1), ui, u8(base, ui + 102), u8(base, ui + 103));
        dump(base, "INPUT-STATE");
    }
}
#endif
#ifdef MGP13_ANDROID
#include <cstdio>
#include <cstring>
namespace raw284 {
thread_local bool on = false;
FILE* file = nullptr;
const unsigned char* mem = nullptr;
unsigned ui = 0, flags = 0, total = 0, limit = 0, rep = 0, captures = 0;
const char* last = "";

unsigned rd284(unsigned a)
{
    if (a < 0x10000u || a >= 0xFFFF0000u) return 0;
    unsigned v = 0; std::memcpy(&v, mem + a, 4); return __builtin_bswap32(v);
}
unsigned read_flags()
{
    if (ui < 0x10000u || ui >= 0xFFFF0000u) return 0;
    return (unsigned(mem[ui + 100]) << 16) | (unsigned(mem[ui + 102]) << 8) | mem[ui + 103];
}
const char* tidy(const char* n) { const char* p = std::strstr(n, "sub_"); return p ? p + 4 : n; }
void repeats() { if (rep) std::fprintf(file, "  x%u\n", rep + 1); rep = 0; }
void check_flags()
{
    const unsigned f = read_flags();
    if (f == flags) return;
    flags = f;
    repeats();
    std::fprintf(file, "*** ui 100/102/103 = %u/%u/%u sesudah %s\n", f >> 16, (f >> 8) & 255, f & 255, tidy(last));
}
}

extern "C" volatile unsigned raw279_epoch;

extern "C" void raw284_hit(const char* name)
{
    using namespace raw284;
    if (!on) return;
    check_flags();
    if (std::strcmp(name, last) == 0) rep++;
    else { repeats(); std::fprintf(file, "%s\n", tidy(name)); last = name; }
    if (++total >= limit) { repeats(); std::fprintf(file, "RAW284 batas %u\n", total); std::fflush(file); on = false; return; }
    if (total % 2000 == 0) std::fflush(file);
    raw279_epoch = raw279_epoch + 2;
}

extern "C" void raw284_arm(const char* what, const unsigned char* base, unsigned queue)
{
    using namespace raw284;
    if (std::strcmp(what, "CONFIRM_START") != 0 || captures >= 2) return;
    if (!file) file = std::fopen((android::GetPaths().external + "/log284.txt").c_str(), "w");
    if (!file) return;
    captures++;
    mem = base;
    ui = rd284(rd284(queue + 1124) + 72);
    flags = read_flags();
    total = 0; rep = 0; limit = 60000; last = "";
    std::fprintf(file, "RAW284 mulai %s ui %u/%u/%u\n", what, flags >> 16, (flags >> 8) & 255, flags & 255);
    on = true;
    raw279_epoch = raw279_epoch + 2;
}

extern "C" void raw284_end()
{
    using namespace raw284;
    if (!on) return;
    check_flags();
    repeats();
    std::fprintf(file, "RAW284 PUSH-END sesudah %u baris\n", total);
    std::fflush(file);
    if (limit > total + 8000) limit = total + 8000;
}
#endif
#ifdef MGP13_ANDROID
#include <cstdio>
#include <cstring>
#include <mutex>
namespace raw285 {
std::mutex lock;
FILE* file = nullptr;
unsigned lines = 0, calls = 0;
struct Seen { unsigned mgr, v[7]; } seen[4] = {};

unsigned rd8(const unsigned char* b, unsigned a) { return (a >= 0x10000u && a < 0xFFFF0000u) ? b[a] : 0u; }
unsigned rd32(const unsigned char* b, unsigned a)
{
    if (a < 0x10000u || a >= 0xFFFF0000u) return 0;
    unsigned v = 0; std::memcpy(&v, b + a, 4); return __builtin_bswap32(v);
}
}

extern "C" void raw286_arm(const unsigned char*, unsigned);
extern "C" void raw291_arm(const unsigned char*, unsigned);
extern unsigned raw292_group;
extern "C" void raw292_dump(const unsigned char*, unsigned);
extern "C" void raw285_hook(unsigned mgr, const unsigned char* base)
{
    using raw285::rd8;
    using raw285::rd32;
    std::lock_guard<std::mutex> l(raw285::lock);
    raw285::calls++;
    if (raw285::lines >= 3000) return;
    if (!raw285::file) raw285::file = std::fopen((android::GetPaths().external + "/log285.txt").c_str(), "w");
    if (!raw285::file) return;
    const unsigned cur = rd32(base, mgr + 84), pop = rd32(base, mgr + 88);
    const unsigned v[7] = { rd8(base, mgr + 104), rd32(base, mgr + 92), cur, cur ? rd32(base, cur + 200) : 0, pop, pop ? rd32(base, pop + 200) : 0, rd8(base, mgr + 106) };
    unsigned k = 0;
    while (k < 3 && raw285::seen[k].mgr && raw285::seen[k].mgr != mgr) k++;
    const bool same = raw285::seen[k].mgr == mgr && std::memcmp(raw285::seen[k].v, v, sizeof v) == 0;
    {
        static unsigned stuck = 0, frames = 0;
        if (v[1] && v[3] == 3) {
            if (stuck != cur) { stuck = cur; frames = 0; }
            if (++frames == 100) raw286_arm(base, cur);
        } else if (stuck == cur) frames = 0;
    }
    {
        static unsigned stuck = 0, frames = 0;
        if (v[1] == 0 && v[3] == 1) {
            if (stuck != cur) { stuck = cur; frames = 0; }
            if (++frames >= 150) raw291_arm(base, cur);
        } else if (stuck == cur) frames = 0;
    }
    {
        static unsigned frames = 0;
        if (v[1] == 0 && v[3] == 1) { if (++frames % 300 == 150) raw292_dump(base, cur); }
        else frames = 0;
    }
    if (same && raw285::calls % 600 != 0) return;
    raw285::seen[k].mgr = mgr;
    std::memcpy(raw285::seen[k].v, v, sizeof v);
    raw285::lines++;
    std::fprintf(raw285::file, "RAW285 n=%u mgr=%08X pindah=%u tujuan=%08X layar=%08X state=%d popup=%08X pstate=%d f106=%u%s\n",
        raw285::calls, mgr, v[0], v[1], v[2], int(v[3]), v[4], int(v[5]), v[6], same ? " (masih)" : "");
    std::fflush(raw285::file);
}
#endif
#ifdef MGP13_ANDROID
extern "C" void raw286_arm(const unsigned char* base, unsigned screen)
{
    using namespace raw284;
    static bool done = false;
    if (done || on) return;
    FILE* out = std::fopen((android::GetPaths().external + "/log286.txt").c_str(), "w");
    if (!out) return;
    done = true;
    if (file) std::fclose(file);
    file = out;
    captures = 2;
    mem = base;
    ui = 0; flags = 0; total = 0; rep = 0; limit = 25000; last = "";
    const unsigned vt = rd284(screen);
    std::fprintf(file, "RAW286 macet layar=%08X vtable=%08X f44=%08X f48=%08X f52=%08X f56=%08X f60=%08X\n",
        screen, vt, rd284(vt + 44), rd284(vt + 48), rd284(vt + 52), rd284(vt + 56), rd284(vt + 60));
    std::fflush(file);
    on = true;
    raw279_epoch = raw279_epoch + 2;
}
#endif
#ifdef MGP13_ANDROID
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
unsigned raw292_group = 0;
namespace raw287 {
std::mutex lock;
FILE* file = nullptr;
unsigned lines = 0, calls = 0, next = 0;
struct Seen { unsigned group; std::string text; } seen[8];
unsigned rd32(const unsigned char* b, unsigned a)
{
    if (a < 0x10000u || a >= 0xFFFF0000u) return 0;
    unsigned v = 0; std::memcpy(&v, b + a, 4); return __builtin_bswap32(v);
}
}

extern "C" void raw287_hook(unsigned group, const unsigned char* base)
{
    using raw287::rd32;
    std::lock_guard<std::mutex> l(raw287::lock);
    raw287::calls++;
    raw292_group = group;
    if (raw287::lines >= 800) return;
    const unsigned count = rd32(base, group + 188), data = rd32(base, group + 196);
    std::string text;
    char part[200];
    for (unsigned i = 0; i < count && i < 24; i++) {
        const unsigned o = rd32(base, data + 8 * i);
        std::snprintf(part, sizeof part, " [%u obj=%08X k=%08X vt=%08X st=%d n24=%u n28=%u f112=%u f272=%u]",
            i, o, rd32(base, data + 8 * i + 4), o ? rd32(base, o) : 0, o ? int(rd32(base, o + 372)) : -1,
            o ? rd32(base, o + 24) : 0, o ? rd32(base, o + 28) : 0, o ? rd32(base, o + 112) : 0, o ? rd32(base, o + 272) : 0);
        text += part;
    }
    unsigned k = 0;
    while (k < 8 && raw287::seen[k].group != group) k++;
    const bool same = k < 8 && raw287::seen[k].text == text;
    if (same && raw287::calls % 300 != 0) return;
    if (k == 8) { k = raw287::next; raw287::next = (raw287::next + 1) % 8; }
    raw287::seen[k].group = group;
    raw287::seen[k].text = text;
    if (!raw287::file) raw287::file = std::fopen((android::GetPaths().external + "/log287.txt").c_str(), "w");
    if (!raw287::file) return;
    raw287::lines++;
    std::fprintf(raw287::file, "RAW287 n=%u grup=%08X isi=%u%s%s\n", raw287::calls, group, count, text.c_str(), same ? " (masih)" : "");
    std::fflush(raw287::file);
}
#endif
#ifdef MGP13_ANDROID
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
namespace raw288 {
std::mutex lock;
FILE* file = nullptr;
unsigned lines = 0;
bool ok(unsigned a) { return a >= 0x10000u && a < 0xFFFF0000u; }
unsigned rd32(const unsigned char* b, unsigned a)
{
    if (!ok(a)) return 0;
    unsigned v = 0; std::memcpy(&v, b + a, 4); return __builtin_bswap32(v);
}
std::string plain(const unsigned char* b, unsigned a, unsigned step)
{
    std::string s;
    for (unsigned i = 0; i < 80 && ok(a); i++) {
        if (step == 2 && b[a + i * 2]) break;
        const unsigned char c = b[a + i * step + step - 1];
        if (c < 32 || c > 126) break;
        s += char(c);
    }
    return s.size() >= 3 ? s : std::string();
}
// the text at a, or behind the pointer stored at a
std::string text(const unsigned char* b, unsigned a)
{
    for (unsigned hop = 0; hop < 3 && ok(a); hop++) {
        std::string s = plain(b, a, 1);
        if (s.empty()) s = plain(b, a, 2);
        if (!s.empty()) return s;
        a = rd32(b, a);
    }
    return "-";
}
bool open()
{
    if (lines >= 4000) return false;
    if (!file) file = std::fopen((android::GetPaths().external + "/log288.txt").c_str(), "w");
    if (!file) return false;
    lines++;
    return true;
}
}

extern "C" void raw288_load(unsigned item, unsigned desc, unsigned extra, const unsigned char* base)
{
    using namespace raw288;
    std::lock_guard<std::mutex> l(raw288::lock);
    if (!raw288::open()) return;
    std::fprintf(raw288::file, "RAW288 MUAT item=%08X f112=%u desc=%08X", item, rd32(base, item + 112), desc);
    for (unsigned o = 0; o <= 20; o += 4) {
        const unsigned v = rd32(base, desc + o);
        std::fprintf(raw288::file, " d%u=%08X \"%s\"", o, v, raw288::text(base, v).c_str());
    }
    const unsigned n1 = rd32(base, desc + 24), p1 = rd32(base, desc + 32);
    for (unsigned i = 0; i < n1 && i < 12; i++) std::fprintf(raw288::file, " a%u=\"%s\"", i, raw288::text(base, rd32(base, p1 + 4 * i)).c_str());
    const unsigned n2 = rd32(base, extra), p2 = rd32(base, extra + 8);
    for (unsigned i = 0; i < n2 && i < 12; i++) std::fprintf(raw288::file, " b%u=\"%s\"", i, raw288::text(base, rd32(base, p2 + 4 * i)).c_str());
    std::fprintf(raw288::file, " na=%u nb=%u\n", n1, n2);
    std::fflush(raw288::file);
}

extern "C" void raw288_done(unsigned item, const unsigned char* base)
{
    std::lock_guard<std::mutex> l(raw288::lock);
    if (!raw288::open()) return;
    std::fprintf(raw288::file, "SELESAI item=%08X %u/%u\n", item, raw288::rd32(base, item + 28) + 1, raw288::rd32(base, item + 24));
    std::fflush(raw288::file);
}
// RAW288 marker
#endif
#ifdef MGP13_ANDROID
#include <cstdio>
#include <cstring>
#include <mutex>
extern "C" void raw290_event(unsigned, unsigned, const unsigned char*);
extern "C" void raw290_listen(unsigned, unsigned, const unsigned char*);
namespace raw289 {
std::mutex lock;
FILE* file = nullptr;
unsigned lines = 0;
bool open()
{
    if (lines >= 6000) return false;
    if (!file) file = std::fopen((android::GetPaths().external + "/log289.txt").c_str(), "w");
    if (!file) return false;
    lines++;
    return true;
}
}

extern "C" void raw289_event(unsigned scene, unsigned name, const unsigned char* base)
{
    raw290_event(scene, name, base);
    std::lock_guard<std::mutex> l(raw289::lock);
    if (!raw289::open()) return;
    char text[96] = {};
    for (unsigned i = 0; i < 95 && name >= 0x10000u && name < 0xFFFF0000u; i++) {
        const unsigned char c = base[name + i];
        if (c < 32 || c > 126) break;
        text[i] = char(c);
    }
    std::fprintf(raw289::file, "RAW289 KEJADIAN scene=%08X \"%s\"\n", scene, text);
    std::fflush(raw289::file);
}

extern "C" void raw289_listen(unsigned signal, unsigned listener, const unsigned char* base)
{
    raw290_listen(signal, listener, base);
    std::lock_guard<std::mutex> l(raw289::lock);
    if (signal < 0x10000u || signal >= 0xFFFF0000u || !raw289::open()) return;
    std::fprintf(raw289::file, "RAW289 PASANG scene=%08X pendengar=%08X banyak=%u\n", signal - 3176, listener, unsigned(base[signal + 4]));
    std::fflush(raw289::file);
}
#endif
#ifdef MGP13_ANDROID
#include <cstdio>
#include <cstring>
#include <mutex>
extern "C" { unsigned raw293_forced[16] = {}; }
namespace raw290 {
std::mutex lock;
struct Entry { unsigned scene, item; bool ready; } table[256] = {};
unsigned next = 0;
unsigned rd32(const unsigned char* b, unsigned a)
{
    if (a < 0x10000u || a >= 0xFFFF0000u) return 0;
    unsigned v = 0; std::memcpy(&v, b + a, 4); return __builtin_bswap32(v);
}
void wr32(unsigned char* b, unsigned a, unsigned v)
{
    v = __builtin_bswap32(v); std::memcpy(b + a, &v, 4);
}
}

// slot = the item's listener (item + 392), signal = the scene's "ready" signal (scene + 3176)
extern "C" void raw290_listen(unsigned slot, unsigned signal, const unsigned char* base)
{
    using namespace raw290;
    std::lock_guard<std::mutex> l(raw290::lock);
    if (slot < 0x20000u || signal < 0x20000u) return;
    const unsigned item = slot - 392, scene = signal - 3176;
    unsigned k = 0;
    while (k < 256 && table[k].scene != scene) k++;
    if (rd32(base, item) != 0x82234C20u) { if (k < 256) table[k].item = 0; return; }
    if (k == 256) { k = next; next = (next + 1) % 256; }
    table[k] = { scene, item, false };
}

extern "C" void raw290_event(unsigned scene, unsigned name, const unsigned char* base)
{
    using namespace raw290;
    std::lock_guard<std::mutex> l(raw290::lock);
    if (name < 0x10000u || name >= 0xFFFF0000u) return;
    const char* text = reinterpret_cast<const char*>(base + name);
    const bool nav = std::strncmp(text, "FRM_NAV_EN", 11) == 0;
    if (!nav && std::strncmp(text, "FRM_LAST_FRAME", 15) != 0) return;
    unsigned k = 0;
    while (k < 256 && table[k].scene != scene) k++;
    if (k == 256 || !table[k].item) return;
    if (nav) { table[k].ready = true; return; }
    const unsigned item = table[k].item;
    if (table[k].ready || rd32(base, item) != 0x82234C20u || rd32(base, item + 372) != 1
        || rd32(base, item + 24) != 1 || rd32(base, item + 28) != 0) return;
    unsigned char* mem = const_cast<unsigned char*>(base);
    wr32(mem, item + 28, 1);
    wr32(mem, item + 372, 2);
    for (unsigned i = 0; i < 16; i++) if (!raw293_forced[i] || i == 15) { raw293_forced[i] = item; break; }
    table[k].item = 0;
    static FILE* file = nullptr;
    if (!file) file = std::fopen((android::GetPaths().external + "/log290.txt").c_str(), "w");
    if (!file) return;
    std::fprintf(file, "RAW290 DIPAKSA SIAP item=%08X scene=%08X\n", item, scene);
    std::fflush(file);
}
#endif
#ifdef MGP13_ANDROID
extern "C" void raw291_arm(const unsigned char* base, unsigned screen)
{
    using namespace raw284;
    static bool done = false;
    if (done || on) return;
    FILE* out = std::fopen((android::GetPaths().external + "/log291.txt").c_str(), "w");
    if (!out) return;
    done = true;
    if (file) std::fclose(file);
    file = out;
    captures = 2;
    mem = base;
    ui = 0; flags = 0; total = 0; rep = 0; limit = 25000; last = "";
    const unsigned vt = rd284(screen);
    std::fprintf(file, "RAW291 macet-state1 layar=%08X vtable=%08X f44=%08X f48=%08X f52=%08X f56=%08X f60=%08X\n",
        screen, vt, rd284(vt + 44), rd284(vt + 48), rd284(vt + 52), rd284(vt + 56), rd284(vt + 60));
    std::fflush(file);
    on = true;
    raw279_epoch = raw279_epoch + 2;
}
#endif
#ifdef MGP13_ANDROID
#include <cstdio>
#include <cstring>
namespace raw292 {
unsigned rd32(const unsigned char* b, unsigned a)
{
    if (a < 0x10000u || a >= 0xFFFF0000u) return 0;
    unsigned v = 0; std::memcpy(&v, b + a, 4); return __builtin_bswap32(v);
}
}

extern "C" void raw292_dump(const unsigned char* base, unsigned screen)
{
    using raw292::rd32;
    static FILE* file = nullptr;
    static unsigned lines = 0;
    if (lines >= 20) return;
    if (!file) file = std::fopen((android::GetPaths().external + "/log292.txt").c_str(), "w");
    if (!file) return;
    lines++;
    const unsigned g = raw292_group;
    std::fprintf(file, "RAW292 layar=%08X grup=%08X status=%u", screen, g, g ? rd32(base, g) : 0);
    const unsigned offs[2] = { 200, 212 };
    for (unsigned n = 0; g && n < 2; n++) {
        const unsigned count = rd32(base, g + offs[n]), data = rd32(base, g + offs[n] + 8);
        std::fprintf(file, "\n  daftar%u isi=%u", offs[n], count);
        // +200 holds item pointers; +212 holds 336-byte records, only its count is printed
        for (unsigned i = 0; n == 0 && i < count && i < 24; i++) {
            const unsigned o = rd32(base, data + 4 * i);
            std::fprintf(file, "\n    [%u item=%08X st=%d n24=%u n28=%u f112=%u scene=%08X]", i, o,
                o ? int(rd32(base, o + 372)) : -1, o ? rd32(base, o + 24) : 0, o ? rd32(base, o + 28) : 0,
                o ? rd32(base, o + 112) : 0, o ? rd32(base, o + 12) : 0);
        }
    }
    std::fprintf(file, "\n");
    std::fflush(file);
}
#endif
#ifdef MGP13_ANDROID
#include <cstdio>
extern "C" void raw293_note(unsigned item)
{
    static FILE* file = nullptr;
    if (!file) file = std::fopen((android::GetPaths().external + "/log293.txt").c_str(), "w");
    if (!file) return;
    std::fprintf(file, "RAW293 DILEPAS PAKSA item=%08X\n", item);
    std::fflush(file);
}
#endif
#ifdef MGP13_ANDROID
// RAW296: log only. Every 5 s print the call stack of the busiest threads.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <signal.h>
#include <sys/syscall.h>
#include <thread>
#include <unistd.h>
#include <vector>
extern "C" void raw296_backtrace(const char*) __asm__("_ZN8platform14PrintBacktraceEPKc");
namespace raw296 {
static char label[96];
static void handler(int) { raw296_backtrace(label); }
static bool stat_of(int tid, char* name, unsigned long long& ticks)
{
    char path[64], line[512];
    std::snprintf(path, sizeof path, "/proc/self/task/%d/stat", tid);
    FILE* f = std::fopen(path, "r");
    if (!f) return false;
    const size_t n = std::fread(line, 1, sizeof line - 1, f);
    std::fclose(f);
    line[n] = 0;
    char* open = std::strchr(line, '(');
    char* close = std::strrchr(line, ')');
    if (!open || !close) return false;
    *close = 0;
    std::snprintf(name, 24, "%s", open + 1);
    unsigned long long user = 0, sys = 0;
    if (std::sscanf(close + 2, "%*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %llu %llu", &user, &sys) != 2) return false;
    ticks = user + sys;
    return true;
}
struct Entry { int tid; unsigned long long ticks, used; char name[24]; };
static std::vector<Entry> snapshot()
{
    std::vector<Entry> out;
    DIR* dir = opendir("/proc/self/task");
    if (!dir) return out;
    while (dirent* d = readdir(dir)) {
        Entry e{};
        e.tid = std::atoi(d->d_name);
        if (e.tid > 0 && stat_of(e.tid, e.name, e.ticks)) out.push_back(e);
    }
    closedir(dir);
    return out;
}
static void run()
{
    std::this_thread::sleep_for(std::chrono::seconds(20));
    struct sigaction sa;
    std::memset(&sa, 0, sizeof sa);
    sa.sa_handler = handler;
    sa.sa_flags = SA_RESTART | SA_ONSTACK;
    const int sig = SIGRTMIN + 6;
    sigaction(sig, &sa, nullptr);
    const int self = int(syscall(SYS_gettid));
    unsigned round = 0;
    for (;;) {
        const std::vector<Entry> before = snapshot();
        std::this_thread::sleep_for(std::chrono::seconds(5));
        std::vector<Entry> now = snapshot();
        for (Entry& e : now) {
            e.used = 0;
            for (const Entry& b : before) if (b.tid == e.tid) e.used = e.ticks - b.ticks;
        }
        std::sort(now.begin(), now.end(), [](const Entry& a, const Entry& b) { return a.used > b.used; });
        ++round;
        unsigned sent = 0;
        for (const Entry& e : now) {
            if (e.tid == self) continue;
            if (sent++ >= 4) break;
            std::snprintf(label, sizeof label, "RAW296 r=%u tid=%d cpu=%llu %s", round, e.tid, e.used, e.name);
            syscall(SYS_tgkill, getpid(), e.tid, sig);
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }
    }
}
struct Start { Start() { if (std::getenv("RAW310_TRACER")) std::thread(run).detach(); } };
static Start start;
}
#endif