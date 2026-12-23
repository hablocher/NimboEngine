target_sources(NimboEngine PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/KeyCode.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/InputMap.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/InputManager.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Gamepad.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/SdlGamepadBackend.cpp")

target_include_directories(NimboEngine PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>")

target_link_libraries(NimboEngine PRIVATE SDL2::SDL2-static)

add_library(NimboInput INTERFACE)
target_link_libraries(NimboInput INTERFACE NimboEngine)
add_library(Nimbo::Input ALIAS NimboEngine)
