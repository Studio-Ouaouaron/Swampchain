include(${CMAKE_CURRENT_LIST_DIR}/CPM.cmake)

set(SWAMPCHAIN_VULKAN_SDK_TAG vulkan-sdk-1.4.363.0)

CPMAddPackage(
        NAME VulkanHeaders
        GITHUB_REPOSITORY KhronosGroup/Vulkan-Headers
        GIT_TAG ${SWAMPCHAIN_VULKAN_SDK_TAG}
)
set(VULKAN_HEADERS_INSTALL_DIR ${VulkanHeaders_SOURCE_DIR} CACHE PATH "" FORCE)

CPMAddPackage(
        NAME volk
        GITHUB_REPOSITORY zeux/volk
        GIT_TAG ${SWAMPCHAIN_VULKAN_SDK_TAG}
)

set(SWAMPCHAIN_SDL3_TAG release-3.4.14)

CPMAddPackage(
        NAME SDL3
        GITHUB_REPOSITORY libsdl-org/SDL
        GIT_TAG ${SWAMPCHAIN_SDL3_TAG}
        OPTIONS
        "SDL_SHARED OFF"
        "SDL_STATIC ON"
        "SDL_TEST_LIBRARY OFF"
        "SDL_TESTS OFF"
        "SDL_EXAMPLES OFF"
        "SDL_INSTALL OFF"
        "SDL_VULKAN ON"
)