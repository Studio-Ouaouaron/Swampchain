#ifndef SWAMPCHAIN_H
#define SWAMPCHAIN_H

#if defined(__cplusplus)
    #include <cstdint>
    #define SWAMP_PTR(T) uint64_t
    #include "device.h"
    #include "input.hpp"
    #include "shared/images.h"
    #include "shared/buffers.h"
#elif defined(__SLANG__)
    #define SWAMP_PTR(T) T*
    #include "shared/images.slang"
    #include "shared/buffers.slang"
#else
    #error "Swampchain: unknown shader language"
#endif

#endif