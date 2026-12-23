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
