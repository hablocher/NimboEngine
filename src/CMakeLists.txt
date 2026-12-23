# Biblioteca compartilhada principal da Engine (gera NimboEngine.lib para compilação/linkagem e NimboEngine.dll/.so para execução).
add_library(NimboEngine SHARED)
add_library(Nimbo::Engine ALIAS NimboEngine)

set_target_properties(NimboEngine PROPERTIES
    EXPORT_NAME "Engine"
    WINDOWS_EXPORT_ALL_SYMBOLS ON
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "NimboEngine"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

target_compile_definitions(NimboEngine
    PRIVATE
        NIMBO_ENGINE_EXPORTS=1)

target_compile_features(NimboEngine PUBLIC cxx_std_20)

add_subdirectory(Core)
add_subdirectory(Platform)
add_subdirectory(Input)
add_subdirectory(Audio)
add_subdirectory(Physics)
add_subdirectory(World)
add_subdirectory(Gameplay)
add_subdirectory(Scripting)
add_subdirectory(AI)
add_subdirectory(Networking)
add_subdirectory(Persistence)
add_subdirectory(Renderer)
if(NIMBO_USE_OGRE)
    add_subdirectory(RendererOgre)
endif()

if(NIMBO_USE_OGRE)
    nimbo_stage_engine_runtime(NimboEngine)
endif()

# Biblioteca estática enxuta (Core + Platform + Networking), sem Ogre/SDL2/Jolt/Audio.
# Ideal para servidores dedicados headless (ex.: NimboServer) em Windows/Linux/Docker.
add_library(NimboCoreNet STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/Logger.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Core/CrashDiagnostics.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Networking/EnetNetworkSession.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Networking/LanDiscovery.cpp")
add_library(Nimbo::CoreNet ALIAS NimboCoreNet)

set_target_properties(NimboCoreNet PROPERTIES
    EXPORT_NAME "CoreNet"
    POSITION_INDEPENDENT_CODE ON
    OUTPUT_NAME "NimboCoreNet"
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

target_include_directories(NimboCoreNet PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Core/include>"
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Platform/include>"
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Networking/include>"
    "$<INSTALL_INTERFACE:include>")

target_compile_features(NimboCoreNet PUBLIC cxx_std_20)

if(NIMBO_USE_ENET AND TARGET nimbo_enet)
    target_compile_definitions(NimboCoreNet PRIVATE NIMBO_HAS_ENET)
    target_link_libraries(NimboCoreNet PRIVATE nimbo_enet)
endif()

if(WIN32)
    target_link_libraries(NimboCoreNet PRIVATE dbghelp)
endif()
