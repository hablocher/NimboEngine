add_library(NimboGameFPS STATIC
    GameFpsApp.cpp)

target_include_directories(NimboGameFPS
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}")

target_link_libraries(NimboGameFPS
    PUBLIC
        Nimbo::Engine)

target_compile_features(NimboGameFPS PUBLIC cxx_std_20)

add_executable(NimboGameFPSDemo
    main.cpp)

target_link_libraries(NimboGameFPSDemo
    PRIVATE
        NimboGameFPS
        Nimbo::Engine)

target_compile_features(NimboGameFPSDemo PRIVATE cxx_std_20)

nimbo_setup_demo_runtime(NimboGameFPSDemo "${CMAKE_CURRENT_SOURCE_DIR}/assets")

if(NIMBO_BUILD_TESTS)
    add_executable(NimboGameFPSDemoTests
        tests/GameFPSDemoTests.cpp)

    target_link_libraries(NimboGameFPSDemoTests
        PRIVATE
            NimboGameFPS
            Nimbo::Engine)

    target_compile_features(NimboGameFPSDemoTests PRIVATE cxx_std_20)
    add_dependencies(NimboGameFPSDemoTests NimboGameFPSDemo)

    add_test(
        NAME NimboGameFPSDemoTests
        COMMAND NimboGameFPSDemoTests)

    set_tests_properties(NimboGameFPSDemoTests PROPERTIES
        PASS_REGULAR_EXPRESSION "Gameplay tests passed")
endif()
