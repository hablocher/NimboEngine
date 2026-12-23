cmake_minimum_required(VERSION 3.25)

project(NimboEngine
    VERSION 0.1.0
    DESCRIPTION "Nimbo Engine - Modular C++20 FPS Engine built on Ogre3D & Jolt Physics"
    LANGUAGES CXX)

option(NIMBO_BUILD_TESTS "Build Nimbo automated tests." ON)
option(NIMBO_BUILD_DEMOS "Build bundled reference demo (GameFPS) alongside the Engine." ON)
option(NIMBO_ENABLE_COVERAGE "Configure the OpenCppCoverage target." OFF)
option(NIMBO_USE_JOLT "Build and use Jolt Physics." ON)
option(NIMBO_USE_OGRE "Build the Ogre rendering backend." ON)
option(NIMBO_USE_ENET "Build and use ENet UDP networking backend." ON)
option(NIMBO_BUILD_DOCUMENTATION "Build Nimbo API documentation with Doxygen." OFF)
option(NIMBO_DOCUMENTATION_ONLY "Configure only the documentation target." OFF)

if(NOT NIMBO_DOCUMENTATION_ONLY)
    list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
    if(NIMBO_USE_OGRE)
        include(NimboOgre)
    endif()
    include(NimboDemoRuntime)
endif()

if(NIMBO_USE_JOLT)
    include(FetchContent)
    set(CPP_EXCEPTIONS_ENABLED OFF CACHE BOOL "" FORCE)
    set(CPP_RTTI_ENABLED OFF CACHE BOOL "" FORCE)
    set(CROSS_PLATFORM_DETERMINISTIC ON CACHE BOOL "" FORCE)
    set(ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    set(USE_STATIC_MSVC_RUNTIME_LIBRARY OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        JoltPhysics
        URL https://github.com/jrouwe/JoltPhysics/archive/refs/tags/v5.6.0.zip
        SOURCE_SUBDIR Build)
    FetchContent_MakeAvailable(JoltPhysics)
endif()

include(FetchContent)
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_Install OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/archive/refs/tags/v3.11.3.zip)
FetchContent_MakeAvailable(nlohmann_json)

set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
FetchContent_Declare(
    miniz
    URL https://github.com/richgel999/miniz/archive/refs/tags/3.0.2.zip)
FetchContent_MakeAvailable(miniz)
unset(CMAKE_POLICY_VERSION_MINIMUM)

FetchContent_Declare(
    Eigen3
    URL https://gitlab.com/libeigen/eigen/-/archive/3.4.0/eigen-3.4.0.zip)
FetchContent_GetProperties(Eigen3)
if(NOT eigen3_POPULATED)
    FetchContent_Populate(Eigen3)
    add_library(Eigen3::Eigen INTERFACE IMPORTED GLOBAL)
    target_include_directories(Eigen3::Eigen INTERFACE "${eigen3_SOURCE_DIR}")
endif()

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_AUDIO OFF CACHE BOOL "" FORCE)
set(SDL_RENDER OFF CACHE BOOL "" FORCE)
set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
set(SDL_JOYSTICK ON CACHE BOOL "" FORCE)
set(SDL_HAPTIC ON CACHE BOOL "" FORCE)
set(SDL_HIDAPI ON CACHE BOOL "" FORCE)
FetchContent_Declare(
    SDL2
    URL https://github.com/libsdl-org/SDL/archive/refs/tags/release-2.30.11.zip)
FetchContent_MakeAvailable(SDL2)

set(BTCPP_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BTCPP_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(BTCPP_GROOT_INTERFACE OFF CACHE BOOL "" FORCE)
set(BTCPP_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(BTCPP_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(BTCPP_SQLITE_LOGGING OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    BehaviorTreeCPP
    URL https://github.com/BehaviorTree/BehaviorTree.CPP/archive/refs/tags/4.6.2.zip)
FetchContent_GetProperties(BehaviorTreeCPP)
if(NOT behaviortreecpp_POPULATED)
    FetchContent_Populate(BehaviorTreeCPP)
    file(READ "${behaviortreecpp_SOURCE_DIR}/CMakeLists.txt" _bt_cmake)
    string(REPLACE "minitrace\n    PUBLIC" "$<BUILD_INTERFACE:minitrace>\n    PUBLIC" _bt_cmake "${_bt_cmake}")
    string(REPLACE "minitrace\r\n    PUBLIC" "$<BUILD_INTERFACE:minitrace>\r\n    PUBLIC" _bt_cmake "${_bt_cmake}")
    file(WRITE "${behaviortreecpp_SOURCE_DIR}/CMakeLists.txt" "${_bt_cmake}")
    add_subdirectory(${behaviortreecpp_SOURCE_DIR} ${behaviortreecpp_BINARY_DIR} EXCLUDE_FROM_ALL)
endif()

if(NIMBO_BUILD_DOCUMENTATION)
    find_package(Doxygen REQUIRED)

    add_custom_target(docs
        COMMAND ${DOXYGEN_EXECUTABLE} "${CMAKE_SOURCE_DIR}/docs/Doxyfile"
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/docs"
        COMMENT "Generating Nimbo Engine API documentation"
        VERBATIM)
endif()

if(NOT NIMBO_DOCUMENTATION_ONLY)
    add_subdirectory(src)

    # Exporta o pacote NimboEngine diretamente da árvore de build para consumo por projetos externos
    set(_nimbo_export_targets NimboEngine NimboCoreNet)
    if(TARGET nimbo_enet)
        list(APPEND _nimbo_export_targets nimbo_enet)
    endif()
    export(TARGETS ${_nimbo_export_targets}
        NAMESPACE Nimbo::
        FILE "${CMAKE_BINARY_DIR}/NimboEngineTargets.cmake")
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/NimboEngineConfig.cmake.in"
        "${CMAKE_BINARY_DIR}/NimboEngineConfig.cmake"
        @ONLY)
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/NimboDemoRuntime.cmake"
        "${CMAKE_BINARY_DIR}/NimboDemoRuntime.cmake"
        COPYONLY)

    # Suporte a cmake --install para distribuição de SDK (include + lib + bin)
    install(TARGETS ${_nimbo_export_targets}
        EXPORT NimboEngineTargets
        RUNTIME DESTINATION bin
        LIBRARY DESTINATION lib
        ARCHIVE DESTINATION lib)
    foreach(_mod Core Platform Input Audio Physics World Gameplay Scripting AI Networking Persistence Renderer RendererOgre)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/${_mod}/include")
            install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/src/${_mod}/include/"
                DESTINATION include)
        endif()
    endforeach()
    install(DIRECTORY "${eigen3_SOURCE_DIR}/Eigen"
        DESTINATION include/eigen3)
    install(EXPORT NimboEngineTargets
        NAMESPACE Nimbo::
        DESTINATION lib/cmake/NimboEngine)
    install(FILES
        "${CMAKE_BINARY_DIR}/NimboEngineConfig.cmake"
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/NimboDemoRuntime.cmake"
        DESTINATION lib/cmake/NimboEngine)

    if(NIMBO_BUILD_TESTS)
        include(CTest)
        enable_testing()
    endif()

    add_subdirectory(tools/MapConverter)

    if(NIMBO_BUILD_DEMOS)
        add_subdirectory(demos/GameFPS)
    endif()

    # Sincronização opcional para a pasta da engine no TrenchBroom (G:/Game Design/TrenchBroom/games/NimboEngine)
    set(NIMBO_TRENCHBROOM_GAME_DIR "G:/Game Design/TrenchBroom/games/NimboEngine" CACHE PATH "Caminho da pasta de configuracao da engine no TrenchBroom")
    if(EXISTS "G:/Game Design/TrenchBroom" AND EXISTS "${CMAKE_SOURCE_DIR}/tools/trenchbroom/games/NimboEngine")
        add_custom_target(sync_trenchbroom_files ALL
            COMMAND ${CMAKE_COMMAND} -E make_directory
                "${NIMBO_TRENCHBROOM_GAME_DIR}"
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_SOURCE_DIR}/tools/trenchbroom/games/NimboEngine"
                "${NIMBO_TRENCHBROOM_GAME_DIR}"
            COMMENT "Sincronizando arquivos de configuracao da engine diretamente para ${NIMBO_TRENCHBROOM_GAME_DIR}"
            VERBATIM)

        add_dependencies(nimbo_map_tool sync_trenchbroom_files)
        if(TARGET NimboGameFPSDemo)
            add_dependencies(NimboGameFPSDemo sync_trenchbroom_files)
        endif()
    endif()

    if(NIMBO_BUILD_TESTS)
        add_subdirectory(tests)
    endif()
endif()
