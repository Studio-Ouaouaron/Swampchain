#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace swamp {
    class Commands;
    class ComputePipeline;
    struct PipelineData;

    /// Runs compute shaders. Only valid inside the function given to Commands::compute().
    class ComputePass
    {
    public:
        void bind(const ComputePipeline& pipeline);

        void barrier();

        template <class T>
            requires std::is_trivially_copyable_v<T>
        void push(const T& data)
        {
            static_assert(sizeof(T) <= 128, "Push constants are limited to 128 bytes");
            static_assert(sizeof(T) % 4 == 0, "The size must be a multiple of 4");
            push_bytes(std::as_bytes(std::span{&data, 1}));
        }

        /// Size in threads, rounded up to whole workgroups. Call bind() first.
        void dispatch(uint32_t x, uint32_t y = 1, uint32_t z = 1);

    private:
        friend class Commands;
        explicit ComputePass(Commands& commands) : commands_(commands) {}
        void push_bytes(std::span<const std::byte> bytes);

        Commands&           commands_;
        const PipelineData* pipeline_ = nullptr;
    };
}