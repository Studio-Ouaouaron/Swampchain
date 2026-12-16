#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>
#include <vector>

#include "Buffer.h"
#include "Color.h"
#include "Image.h"

namespace swamp {
    class Commands;
    class GraphicsPipeline;
    struct PipelineData;

    struct ColorTarget
    {
        Image                image;
        std::optional<Color> clear = {}; ///< Without it, the image keeps its content.
    };
    struct DepthTarget
    {
        Image                image;
        std::optional<float> clear = {};
    };
    /// The images a graphics pass draws to. They must all have the same size.
    struct Targets
    {
        std::vector<ColorTarget>   colors = {};
        std::optional<DepthTarget> depth  = {};
    };

    /// What draw_indirect() reads, usually written by a compute shader.
    struct DrawArgs
    {
        uint32_t vertex_count   = 0;
        uint32_t instance_count = 1;
        uint32_t first_vertex   = 0;
        uint32_t first_instance = 0;
    };

    /// Draws triangles. Only valid inside the function given to Commands::graphics().
    class GraphicsPass
    {
    public:
        void bind(const GraphicsPipeline& pipeline);

        template <class T>
            requires std::is_trivially_copyable_v<T>
        void push(const T& data)
        {
            static_assert(sizeof(T) <= 128, "Push constants are limited to 128 bytes");
            static_assert(sizeof(T) % 4 == 0, "The size must be a multiple of 4");
            push_bytes(std::as_bytes(std::span{&data, 1}));
        }

        /// There is no vertex buffer: the shader reads its vertices from a Span, with SV_VertexID.
        void draw(uint32_t vertex_count, uint32_t instance_count = 1);

        /// One draw for each element.
        void draw_indirect(const Slice<DrawArgs>& draws);

    private:
        friend class Commands;
        GraphicsPass(Commands& commands, const Targets& targets) : commands_(commands), targets_(targets) {}
        void push_bytes(std::span<const std::byte> bytes);

        Commands&           commands_;
        const Targets&      targets_;
        const PipelineData* pipeline_ = nullptr;
    };
}