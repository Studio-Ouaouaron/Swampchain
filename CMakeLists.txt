cmake_minimum_required(VERSION 3.25)
project(Swampchain LANGUAGES CXX)

include(cmake/deps.cmake)


option(SWAMPCHAIN_BUILD_EXAMPLES "Build the Swampchain examples" ${PROJECT_IS_TOP_LEVEL})
option(SWAMPCHAIN_BUILD_SLANG "Build the runtime Slang compiler" ON)

add_library(Swampchain STATIC
        src/device.cpp
        include/swampchain/device.h
        src/vmem.cpp
        src/vmem.h
        src/StableVector.h
        src/GenerationnalPool.h
        src/Window.cpp
        src/Window_impl.hpp
        include/swampchain/Handle.h
        include/swampchain/input.hpp
        src/input.cpp
        include/swampchain/Error.hpp
        src/device_impl.hpp
        include/swampchain/Resource.h
        src/resource_impl.hpp
        include/swampchain/Ticket.h
        src/Ticket.cpp
        src/submit.cpp
        include/swampchain/Commands.h
        include/swampchain/Color.h
        src/Commands.cpp
        src/vma.cpp
        include/swampchain/Image.h
        src/Image_impl.hpp
        src/Image.cpp
        src/bindless.hpp
        src/bindless.cpp
        include/swampchain/ComputePipeline.h
        src/Pipeline_impl.hpp
        src/Pipeline.cpp
        include/swampchain/ComputePass.h
        src/slang.cpp
        include/swampchain/slang.h
        include/swampchain/shared/images.h
        include/swampchain/Buffer.h
        include/swampchain/shared/buffers.h
        src/Buffer_impl.hpp
        src/Buffer.cpp
        src/ShaderErrors.hpp
        src/ShaderErrors.cpp
        include/swampchain/GraphicsPipeline.h
        include/swampchain/GraphicsPass.h
)

add_library(swampchain::swampchain ALIAS Swampchain)
target_compile_features(Swampchain PUBLIC cxx_std_23)

target_include_directories(Swampchain
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:include>
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
)



target_link_libraries(Swampchain
        PRIVATE
            Vulkan::Headers
            volk::volk
            SDL3::SDL3
            GPUOpen::VulkanMemoryAllocator
            slang::slang
)

target_compile_definitions(Swampchain
        PRIVATE
            VK_NO_PROTOTYPES
            VMA_STATIC_VULKAN_FUNCTIONS=0
            VMA_DYNAMIC_VULKAN_FUNCTIONS=1
            SWAMPCHAIN_INCLUDE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/include"
)

if(SWAMPCHAIN_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(MSVC)
    target_compile_options(Swampchain PRIVATE /W4)
else()
    target_compile_options(Swampchain PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
endif()