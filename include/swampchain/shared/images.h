#pragma once
#include <concepts>
#include <cstdint>

#include "../Image.h"

namespace swamp {
    /// What an image can contain, the same types as in images.slang.
    template <class T>
    concept TexelType = std::same_as<T, float> || std::same_as<T, uint32_t>;

    /// An image in a struct shared with shaders. Converts from Image by itself.
    template <TexelType T>
    struct Image2D
    {
        uint32_t index = 0;
        Image2D() = default;
        Image2D(const Image& image) : index(image.index_for(std::same_as<T, uint32_t>, false)) {}
    };

    template <TexelType T>
    struct Image3D
    {
        uint32_t index = 0;
        Image3D() = default;
        Image3D(const Image& image) : index(image.index_for(std::same_as<T, uint32_t>, true)) {}
    };
}