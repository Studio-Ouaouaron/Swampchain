#pragma once
#include <optional>
#include <variant>

#include "Handle.h"
#include "Window.h"


namespace swamp
{
    struct QuitEvent { };


    using Event = std::variant<QuitEvent>;

    std::optional<Event> poll_event();
}
