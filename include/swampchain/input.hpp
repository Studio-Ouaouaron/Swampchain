#pragma once
#include <optional>
#include <variant>

#include "Handle.h"
#include "Window.h"


namespace swamp
{
    enum class Key : uint16_t
    {
        A = 4, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
        Num1 = 30, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9, Num0,
        Enter = 40, Escape, Backspace, Tab, Space,
        Minus = 45, Equals, LeftBracket, RightBracket, Backslash,
        Semicolon = 51, Apostrophe, Grave, Comma, Period, Slash, CapsLock,
        F1 = 58, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
        PrintScreen = 70, ScrollLock, Pause, Insert, Home, PageUp, Delete, End, PageDown,
        Right = 79, Left, Down, Up,
        NumLock = 83, KeypadDivide, KeypadMultiply, KeypadMinus, KeypadPlus, KeypadEnter,
        Keypad1 = 89, Keypad2, Keypad3, Keypad4, Keypad5, Keypad6, Keypad7, Keypad8, Keypad9, Keypad0, KeypadPeriod,
        IsoBackslash = 100, ///< Next to left shift, on ISO keyboards only.
        LeftCtrl = 224, LeftShift, LeftAlt, LeftSuper, RightCtrl, RightShift, RightAlt, RightSuper,
    };

    enum class MouseButton : uint8_t { Left = 1, Middle, Right, Back, Forward };

    struct QuitEvent { };                  ///< The last window was closed, or the system asks to quit.
    struct CloseEvent { Window window; };  ///< The close button. The window stays open until you destroy it.
    struct ResizeEvent { Window window; uint32_t width; uint32_t height; }; ///< In pixels, never 0.
    struct KeyEvent { Window window; Key key; bool down; };                 ///< Not sent again while the key is held.
    struct MouseMoveEvent { Window window; float dx; float dy; };           ///< dy is positive when moving down.
    struct MouseButtonEvent { Window window; MouseButton button; bool down; };
    struct MouseWheelEvent { Window window; float x; float y; };            ///< y is positive when scrolling up, x to the right.

    using Event = std::variant<QuitEvent, CloseEvent, ResizeEvent, KeyEvent, MouseMoveEvent, MouseButtonEvent, MouseWheelEvent>;

    /// The state as of the last Device::poll_event().
    [[nodiscard]] bool is_key_down(Key key);
    [[nodiscard]] bool is_button_down(MouseButton button);
}
