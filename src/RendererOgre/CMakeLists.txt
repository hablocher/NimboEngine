# Backend Ogre reutilizável encapsulado na NimboEngine.
target_sources(NimboEngine PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/OgreRenderer.cpp")

target_include_directories(NimboEngine PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>")

target_include_directories(NimboEngine PRIVATE
    "${OGRE_INCLUDE_DIRS}")

target_link_libraries(NimboEngine PRIVATE
    OgreMain
    OgreBites)

target_compile_definitions(NimboEngine PRIVATE
    NIMBO_OGRE_MEDIA_DIR="${OGRE_MEDIA_DIR}")

add_library(NimboRendererOgre INTERFACE)
target_link_libraries(NimboRendererOgre INTERFACE NimboEngine)
add_library(Nimbo::RendererOgre ALIAS NimboEngine)
