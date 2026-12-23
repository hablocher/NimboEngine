target_sources(NimboEngine PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/SaveRestore.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/PhysicsDebrisPersistence.cpp")

target_include_directories(NimboEngine PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>")

add_library(NimboPersistence INTERFACE)
target_link_libraries(NimboPersistence INTERFACE NimboEngine)
add_library(Nimbo::Persistence ALIAS NimboEngine)
