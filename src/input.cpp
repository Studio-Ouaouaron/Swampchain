#include <SDL3/SDL.h>

#include "swampchain/input.hpp"
#include "resource_impl.hpp"
#include "Window_impl.hpp"


namespace swamp
{
    std::optional<Event> Device::poll_event()
    {
        SDL_Event e;
        while (SDL_PollEvent(&e))
        {
            if (e.type == SDL_EVENT_QUIT) return QuitEvent{};

            // Every other event belongs to a window. Skip it if that window was destroyed.
            const Window window{impl_.get(), load_handle(SDL_GetWindowFromEvent(&e))};
            if (!window.valid()) continue;

            switch (e.type)
            {
                case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
                    return CloseEvent{window};

                case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                    if (e.window.data1 <= 0 || e.window.data2 <= 0) break;
                    return ResizeEvent{window, static_cast<uint32_t>(e.window.data1), static_cast<uint32_t>(e.window.data2)};

                case SDL_EVENT_KEY_DOWN:
                case SDL_EVENT_KEY_UP:
                    if (e.key.repeat) break;
                    return KeyEvent{window, static_cast<Key>(e.key.scancode), e.key.down};

                case SDL_EVENT_MOUSE_MOTION:
                    return MouseMoveEvent{window, e.motion.xrel, e.motion.yrel};

                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                case SDL_EVENT_MOUSE_BUTTON_UP:
                    return MouseButtonEvent{window, static_cast<MouseButton>(e.button.button), e.button.down};

                case SDL_EVENT_MOUSE_WHEEL: {
                    // Undo the "natural scrolling" system setting, so up is always up.
                    const float sign = e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0f : 1.0f;
                    return MouseWheelEvent{window, e.wheel.x * sign, e.wheel.y * sign};
                }

                default: break; /// Continue until we find a supported event.
            }
        }
        return std::nullopt;
    }

    bool
    is_button_down(MouseButton button)
    {
        return SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_MASK(static_cast<int>(button));
    }
    bool
    is_key_down(Key key)
    {
        return SDL_GetKeyboardState(nullptr)[static_cast<int>(key)];
    }
}