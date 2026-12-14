// 仅由交互窗口使用。waitKey 没有可移植的松键事件，不能用按键自动重复来估算按住时间。
#pragma once

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <ApplicationServices/ApplicationServices.h>
#else
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <memory>
#include <stdexcept>
#endif

namespace light_maze_ui {

struct RotationKeys {
    bool a = false;
    bool d = false;
    bool fine = false;
};

// 由窗口主循环持有。只有游戏窗口收到 A/D 后才跟踪此次长按，松开或失焦就结束。
// 切换应用后，即使用户在其他窗口按同一个键，也不会继续转动镜面。
class RotationInput {
public:
    RotationKeys poll(int key) {
        const bool pressed = key == 'a' || key == 'A' || key == 'd' || key == 'D';
        if (!tracking_ && !pressed) return {};
        const RotationKeys state = readState();
        tracking_ = state.a || state.d;
        return state;
    }

private:
    bool tracking_ = false;
#if defined(_WIN32)
    RotationKeys readState() const {
        // GetActiveWindow 只返回本线程的活动窗口。高位表示当前仍按下，低位不能用作持续状态。
        const HWND active = GetActiveWindow();
        if (!active || active != GetForegroundWindow()) return {};
        const auto down = [](int v) { return (GetAsyncKeyState(v) & 0x8000) != 0; };
        return {down('A'), down('D'), down(VK_SHIFT)};
    }
#elif defined(__APPLE__)
    RotationKeys readState() const {
        ProcessSerialNumber front{}, self{};
        Boolean same = false;
        if (GetFrontProcess(&front) || GetCurrentProcess(&self) ||
            SameProcess(&front, &self, &same) || !same) return {};
        const auto down = [](CGKeyCode k) {
            return CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, k);
        };
        return {down(0), down(2), down(56) || down(60)};
    }
#else
    // Ubuntu 课程虚拟机使用 X11。连接仅在真正启动窗口时创建，--check 不需要 DISPLAY。
    std::unique_ptr<Display, decltype(&XCloseDisplay)> display_{XOpenDisplay(nullptr), XCloseDisplay};
    Window gameFocus_ = None;
    RotationKeys readState() {
        Display* display = display_.get();
        if (!display) throw std::runtime_error("Continuous rotation requires an X11 display");
        Window focus;
        int revert;
        XGetInputFocus(display, &focus, &revert);
        if (focus == None || focus == PointerRoot) return {};
        if (!tracking_) gameFocus_ = focus;  // 本次长按由 HighGUI 的按下事件启动。
        if (focus != gameFocus_) return {};

        char map[32]{};
        XQueryKeymap(display, map);
        const auto down = [&](KeySym symbol) {
            const KeyCode code = XKeysymToKeycode(display, symbol);
            return code != 0 && (map[code / 8] & (1 << (code % 8))) != 0;
        };
        return {down(XK_a), down(XK_d), down(XK_Shift_L) || down(XK_Shift_R)};
    }
#endif
};

}  // namespace light_maze_ui
