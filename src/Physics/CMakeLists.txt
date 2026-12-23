target_sources(NimboEngine PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/PhysicsFactory.cpp")

target_include_directories(NimboEngine PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>")

if(NIMBO_USE_JOLT)
    target_sources(NimboEngine PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/JoltPhysicsWorld.cpp")
    target_link_libraries(NimboEngine PRIVATE Jolt)
    target_compile_definitions(NimboEngine PRIVATE NIMBO_USE_JOLT=1)
endif()

add_library(NimboPhysics INTERFACE)
target_link_libraries(NimboPhysics INTERFACE NimboEngine)
add_library(Nimbo::Physics ALIAS NimboEngine)
