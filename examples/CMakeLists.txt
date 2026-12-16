# basic program
add_executable(swampchain_device device/main.cpp
        buffer/main.cpp)
target_link_libraries(swampchain_device PRIVATE swampchain::swampchain)

#image
add_executable(swampchain_image image/main.cpp)
target_link_libraries(swampchain_image PRIVATE swampchain::swampchain)


add_executable(swampchain_gradient gradient/main.cpp)
target_link_libraries(swampchain_gradient PRIVATE swampchain::swampchain)
target_compile_definitions(swampchain_gradient PRIVATE EXAMPLE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/gradient")

add_executable(swampchain_buffer buffer/main.cpp
        buffer/double.h)
target_link_libraries(swampchain_buffer PRIVATE swampchain::swampchain)
target_compile_definitions(swampchain_buffer PRIVATE EXAMPLE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/buffer")