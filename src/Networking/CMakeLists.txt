target_include_directories(NimboEngine PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>")

if(NIMBO_USE_ENET)
    include(FetchContent)
    FetchContent_Declare(nimbo_enet
        URL https://github.com/lsalzman/enet/archive/refs/tags/v1.3.18.tar.gz)
    FetchContent_GetProperties(nimbo_enet)
    if(NOT nimbo_enet_POPULATED)
        FetchContent_Populate(nimbo_enet)
    endif()

    set(_nimbo_enet_sources
        "${nimbo_enet_SOURCE_DIR}/callbacks.c"
        "${nimbo_enet_SOURCE_DIR}/compress.c"
        "${nimbo_enet_SOURCE_DIR}/host.c"
        "${nimbo_enet_SOURCE_DIR}/list.c"
        "${nimbo_enet_SOURCE_DIR}/packet.c"
        "${nimbo_enet_SOURCE_DIR}/peer.c"
        "${nimbo_enet_SOURCE_DIR}/protocol.c"
        "${nimbo_enet_SOURCE_DIR}/unix.c"
        "${nimbo_enet_SOURCE_DIR}/win32.c")

    add_library(nimbo_enet STATIC ${_nimbo_enet_sources})
    target_include_directories(nimbo_enet PUBLIC "$<BUILD_INTERFACE:${nimbo_enet_SOURCE_DIR}/include>")
    set_target_properties(nimbo_enet PROPERTIES POSITION_INDEPENDENT_CODE ON)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        set_property(TARGET nimbo_enet PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
        target_compile_options(nimbo_enet PRIVATE "$<$<CONFIG:Debug>:/MDd>" "$<$<NOT:$<CONFIG:Debug>>:/MD>")
    endif()
    if(WIN32)
        target_compile_definitions(nimbo_enet PUBLIC WIN32_LEAN_AND_MEAN _WINSOCK_DEPRECATED_NO_WARNINGS)
        target_link_libraries(nimbo_enet PUBLIC ws2_32 winmm)
    endif()

    target_compile_definitions(NimboEngine PRIVATE NIMBO_HAS_ENET)
    target_link_libraries(NimboEngine PRIVATE nimbo_enet)
endif()

target_sources(NimboEngine PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/EnetNetworkSession.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/LanDiscovery.cpp")

add_library(NimboNetworking INTERFACE)
target_link_libraries(NimboNetworking INTERFACE NimboEngine)
add_library(Nimbo::Networking ALIAS NimboEngine)
