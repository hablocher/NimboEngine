target_include_directories(NimboEngine PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>")

add_library(NimboNetworking INTERFACE)
target_link_libraries(NimboNetworking INTERFACE NimboEngine)
add_library(Nimbo::Networking ALIAS NimboEngine)
