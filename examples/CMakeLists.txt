# basic program
add_executable(swampchain_device device/main.cpp)
target_link_libraries(swampchain_device PRIVATE swampchain::swampchain)

