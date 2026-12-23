target_sources(NimboEngine PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/RendererFactory.cpp")

target_include_directories(NimboEngine PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>")

add_library(NimboRenderer INTERFACE)
target_link_libraries(NimboRenderer INTERFACE NimboEngine)
add_library(Nimbo::Renderer ALIAS NimboEngine)
