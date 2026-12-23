target_sources(NimboEngine PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/MapFormatTrenchBroom.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/MapLoader.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/MapSceneBuilder.cpp")

target_include_directories(NimboEngine PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>")

target_link_libraries(NimboEngine PRIVATE nlohmann_json::nlohmann_json)

add_library(NimboWorld INTERFACE)
target_link_libraries(NimboWorld INTERFACE NimboEngine)
add_library(Nimbo::World ALIAS NimboEngine)
