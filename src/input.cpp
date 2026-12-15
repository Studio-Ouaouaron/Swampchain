#include "SDL3/SDL_events.h"
#include "swampchain/input.hpp"


namespace swamp
{
std::optional<Event> poll_event()
{
    SDL_Event e;
    while (SDL_PollEvent(&e))
    {
        switch (e.type)
        {
            case SDL_EVENT_QUIT: {
                return QuitEvent{};
            };
            default: break; /// Continue until we find a supported event.
        }
    }

    return std::nullopt;
}

}