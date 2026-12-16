#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "ComputePipeline.h" // PipelineError
#include "Image.h"

namespace swamp {
    enum class Topology { TRIANGLES, TRIANGLE_STRIP, LINES, POINTS };
    enum class Cull     { NONE, BACK, FRONT };
    enum class Blend    { NONE, ALPHA, ADD };
    enum class Compare  { ALWAYS, LESS, LESS_EQUAL, GREATER, GREATER_EQUAL };

    class GraphicsPipeline : public Resource<PipelineData>
    {
    public:
        struct CreateInfo
        {
            std::filesystem::path file;
            std::string           vertex_entry   = "vertex_main";
            std::string           fragment_entry = "fragment_main";

            /// The formats of the images it draws to.
            std::vector<Format>   color_formats = { Format::RGBA8 };
            std::optional<Format> depth_format  = {};

            Topology topology      = Topology::TRIANGLES;
            Cull     cull          = Cull::NONE; ///< Front faces are counter-clockwise on screen.
            Blend    blend         = Blend::NONE;
            Compare  depth_compare = Compare::LESS;
            bool     depth_write   = true;
        };
        using Error = PipelineError;

    private:
        friend class Device;
        friend class GraphicsPass;
        GraphicsPipeline(DeviceImpl* device, Handle<PipelineData> handle) : Resource(device, handle) {}
    };
}