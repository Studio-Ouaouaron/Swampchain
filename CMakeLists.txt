cmake_minimum_required(VERSION 3.25)
project(Swampchain LANGUAGES CXX)

option(SWAMPCHAIN_BUILD_EXAMPLES "Build the Swampchain examples" ${PROJECT_IS_TOP_LEVEL})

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


include(cmake/deps.cmake)

target_link_libraries(Swampchain
        PRIVATE
            Vulkan::Headers
            volk::volk
            SDL3::SDL3
)

target_compile_definitions(Swampchain
        PRIVATE
            VK_NO_PROTOTYPES
)

if(SWAMPCHAIN_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(MSVC)
    target_compile_options(Swampchain PRIVATE /W4)
else()
    target_compile_options(Swampchain PRIVATE -Wall -Wextra)
endif()