#ifndef SWAMPCHAIN_CORE_H
#define SWAMPCHAIN_CORE_H

#if defined(__cplusplus)
    #include <cstdint>
    #define SWAMP_PTR(T) uint64_t
    #include "device.h"
    #include "input.hpp"
#elif defined(__SLANG__)
    #define SWAMP_PTR(T) T*
    [[vk::binding(0, 0)]] RWTexture2D<float4> swamp_images[];


#else
#error "Swampchain: unknown shader language"
#endif

#endif