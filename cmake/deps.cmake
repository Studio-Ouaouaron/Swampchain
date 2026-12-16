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

CPMAddPackage(
        NAME VulkanMemoryAllocator
        GITHUB_REPOSITORY GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator
        GIT_TAG v3.5.0
        SYSTEM YES
)

set(SWAMPCHAIN_SLANG_VERSION 2026.24.1)

if(WIN32)
    set(SLANG_ARCHIVE windows-x86_64.zip)
elseif(UNIX AND NOT APPLE)
    set(SLANG_ARCHIVE linux-x86_64.tar.gz)
else()
    message(FATAL_ERROR "Add the Slang package for this platform in cmake/slang.cmake")
endif()

CPMAddPackage(
        NAME slang_prebuilt
        VERSION ${SWAMPCHAIN_SLANG_VERSION}
        URL https://github.com/shader-slang/slang/releases/download/v${SWAMPCHAIN_SLANG_VERSION}/slang-${SWAMPCHAIN_SLANG_VERSION}-${SLANG_ARCHIVE}
        DOWNLOAD_ONLY YES
)

set(CMAKE_FIND_PACKAGE_TARGETS_GLOBAL TRUE) # so other folders can link to it
find_package(slang CONFIG REQUIRED PATHS ${slang_prebuilt_SOURCE_DIR} NO_DEFAULT_PATH)