target_include_directories(NimboEngine PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>")

add_library(NimboPlatform INTERFACE)
target_link_libraries(NimboPlatform INTERFACE NimboEngine)
add_library(Nimbo::Platform ALIAS NimboEngine)
