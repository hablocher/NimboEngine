# ==============================================================================
# SUÍTE MODULAR DE TESTES AUTOMATIZADOS - NIMBO ENGINE
# ==============================================================================
# Os testes são quebrados em arquivos menores por assunto/funcionalidade para
# permitir compilação e execução inteligente apenas dos testes impactados.

# 1. Core & Platform
add_executable(NimboCorePlatformTests
    CorePlatformTests.cpp)
target_link_libraries(NimboCorePlatformTests PRIVATE Nimbo::Engine miniz)
target_compile_features(NimboCorePlatformTests PRIVATE cxx_std_20)
nimbo_copy_engine_runtime(NimboCorePlatformTests)
add_test(NAME NimboCorePlatformTests COMMAND NimboCorePlatformTests)
set_tests_properties(NimboCorePlatformTests PROPERTIES
    LABELS "Core;Platform"
    PASS_REGULAR_EXPRESSION "All tests passed")

# 2. Architecture Contracts
add_executable(NimboArchitectureTests
    ArchitectureTests.cpp)
target_link_libraries(NimboArchitectureTests PRIVATE Nimbo::Engine)
target_compile_features(NimboArchitectureTests PRIVATE cxx_std_20)
nimbo_copy_engine_runtime(NimboArchitectureTests)
add_test(NAME NimboArchitectureTests COMMAND NimboArchitectureTests)
set_tests_properties(NimboArchitectureTests PROPERTIES
    LABELS "Architecture"
    PASS_REGULAR_EXPRESSION "Architecture contracts compiled")

add_executable(NimboScriptingTests ScriptingTests.cpp)
target_link_libraries(NimboScriptingTests PRIVATE Nimbo::Engine)
target_compile_features(NimboScriptingTests PRIVATE cxx_std_20)
nimbo_copy_engine_runtime(NimboScriptingTests)
add_test(NAME NimboScriptingTests COMMAND NimboScriptingTests)
set_tests_properties(NimboScriptingTests PROPERTIES LABELS "Scripting;Lua"
    PASS_REGULAR_EXPRESSION "NimboScriptingTests: OK")

add_executable(NimboMapTriggerTests MapTriggerTests.cpp)
target_link_libraries(NimboMapTriggerTests PRIVATE Nimbo::Engine)
target_compile_features(NimboMapTriggerTests PRIVATE cxx_std_20)
nimbo_copy_engine_runtime(NimboMapTriggerTests)
add_test(NAME NimboMapTriggerTests COMMAND NimboMapTriggerTests)
set_tests_properties(NimboMapTriggerTests PROPERTIES LABELS "Gameplay;World;Scripting"
    PASS_REGULAR_EXPRESSION "NimboMapTriggerTests: OK")

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME NimboArchitectureBoundaryTests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/ArchitectureBoundaryTests.py")
    set_tests_properties(NimboArchitectureBoundaryTests PROPERTIES LABELS "Architecture")
endif()

if(NIMBO_USE_OGRE)
    add_executable(NimboRendererAnimationTests RendererAnimationTests.cpp)
    target_include_directories(NimboRendererAnimationTests PRIVATE
        "${CMAKE_SOURCE_DIR}/src/RendererOgre" ${OGRE_INCLUDE_DIRS})
    target_link_libraries(NimboRendererAnimationTests PRIVATE Nimbo::Engine OgreMain)
    target_compile_features(NimboRendererAnimationTests PRIVATE cxx_std_20)
    nimbo_copy_engine_runtime(NimboRendererAnimationTests)
    add_test(NAME NimboRendererAnimationTests COMMAND NimboRendererAnimationTests)
    set_tests_properties(NimboRendererAnimationTests PROPERTIES
        LABELS "Renderer;Animation"
        PASS_REGULAR_EXPRESSION "NimboRendererAnimationTests: OK")
endif()

# 3. Gameplay - Locomoção, Salto, Voo, Escada, Rampa e Teletransporte
add_executable(NimboGameplayLocomotionTests
    gameplay/GameplayLocomotionTests.cpp)
target_link_libraries(NimboGameplayLocomotionTests PRIVATE Nimbo::Engine)
target_compile_features(NimboGameplayLocomotionTests PRIVATE cxx_std_20)
nimbo_copy_engine_runtime(NimboGameplayLocomotionTests)
add_test(NAME NimboGameplayLocomotionTests COMMAND NimboGameplayLocomotionTests)
set_tests_properties(NimboGameplayLocomotionTests PROPERTIES
    LABELS "Gameplay;Locomotion"
    PASS_REGULAR_EXPRESSION "All gameplay locomotion tests passed")

# 4. Gameplay - Combate, Balística, Destruição, Detritos e Defesa Tática
add_executable(NimboGameplayCombatAndDestructionTests
    gameplay/GameplayCombatAndDestructionTests.cpp)
target_link_libraries(NimboGameplayCombatAndDestructionTests PRIVATE Nimbo::Engine)
target_compile_features(NimboGameplayCombatAndDestructionTests PRIVATE cxx_std_20)
nimbo_copy_engine_runtime(NimboGameplayCombatAndDestructionTests)
add_test(NAME NimboGameplayCombatAndDestructionTests COMMAND NimboGameplayCombatAndDestructionTests)
set_tests_properties(NimboGameplayCombatAndDestructionTests PROPERTIES
    LABELS "Gameplay;Combat;Destruction"
    PASS_REGULAR_EXPRESSION "All gameplay combat and destruction tests passed")

# 5. Gameplay - HUD, Persistência de Sessão e Ciclo de Dia/Noite
add_executable(NimboGameplayHudAndCycleTests
    gameplay/GameplayHudAndCycleTests.cpp)
target_link_libraries(NimboGameplayHudAndCycleTests PRIVATE Nimbo::Engine)
target_compile_features(NimboGameplayHudAndCycleTests PRIVATE cxx_std_20)
nimbo_copy_engine_runtime(NimboGameplayHudAndCycleTests)
add_test(NAME NimboGameplayHudAndCycleTests COMMAND NimboGameplayHudAndCycleTests)
set_tests_properties(NimboGameplayHudAndCycleTests PROPERTIES
    LABELS "Gameplay;Hud;DayNight;Persistence"
    PASS_REGULAR_EXPRESSION "All gameplay HUD, persistence and cycle tests passed")

# 6. World & Map Loader
add_executable(NimboWorldTests
    WorldTests.cpp)
target_link_libraries(NimboWorldTests PRIVATE Nimbo::Engine)
target_compile_features(NimboWorldTests PRIVATE cxx_std_20)
nimbo_copy_engine_runtime(NimboWorldTests)
add_test(NAME NimboWorldTests COMMAND NimboWorldTests)
set_tests_properties(NimboWorldTests PROPERTIES
    LABELS "World"
    PASS_REGULAR_EXPRESSION "All world tests passed")

# 7. Input & Gamepad
add_executable(NimboInputTests
    InputTests.cpp)
target_link_libraries(NimboInputTests PRIVATE Nimbo::Engine SDL2::SDL2-static)
target_compile_features(NimboInputTests PRIVATE cxx_std_20)
nimbo_copy_engine_runtime(NimboInputTests)
add_test(NAME NimboInputTests COMMAND NimboInputTests)
set_tests_properties(NimboInputTests PROPERTIES
    LABELS "Input"
    PASS_REGULAR_EXPRESSION "All input engine tests passed")

# 8. AI - Percepção (VisionCone, HearingSensor, Blackboard) & DeterministicRng
add_executable(NimboAiPerceptionAndRngTests
    ai/AiPerceptionAndRngTests.cpp)
target_link_libraries(NimboAiPerceptionAndRngTests PRIVATE Nimbo::Engine)
target_compile_features(NimboAiPerceptionAndRngTests PRIVATE cxx_std_20)
nimbo_copy_engine_runtime(NimboAiPerceptionAndRngTests)
add_test(NAME NimboAiPerceptionAndRngTests COMMAND NimboAiPerceptionAndRngTests)
set_tests_properties(NimboAiPerceptionAndRngTests PROPERTIES
    LABELS "AI;Perception"
    PASS_REGULAR_EXPRESSION "All AI perception and RNG tests passed")

# 9. AI - Steering Behaviors, TacticalBotAi & ReaperCombat
add_executable(NimboAiSteeringAndTacticalTests
    ai/AiSteeringAndTacticalTests.cpp)
target_link_libraries(NimboAiSteeringAndTacticalTests PRIVATE Nimbo::Engine)
target_compile_features(NimboAiSteeringAndTacticalTests PRIVATE cxx_std_20)
nimbo_copy_engine_runtime(NimboAiSteeringAndTacticalTests)
add_test(NAME NimboAiSteeringAndTacticalTests COMMAND NimboAiSteeringAndTacticalTests)
set_tests_properties(NimboAiSteeringAndTacticalTests PROPERTIES
    LABELS "AI;Steering;Tactical"
    PASS_REGULAR_EXPRESSION "All AI steering and tactical tests passed")

# 10. AI - BehaviorTree.CPP v4 & Groot2 XML External Assets
add_executable(NimboAiBehaviorTreeTests
    ai/AiBehaviorTreeTests.cpp)
target_link_libraries(NimboAiBehaviorTreeTests PRIVATE Nimbo::Engine)
target_compile_features(NimboAiBehaviorTreeTests PRIVATE cxx_std_20)
nimbo_copy_engine_runtime(NimboAiBehaviorTreeTests)
add_test(NAME NimboAiBehaviorTreeTests COMMAND NimboAiBehaviorTreeTests)
set_tests_properties(NimboAiBehaviorTreeTests PROPERTIES
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    LABELS "AI;BehaviorTree"
    PASS_REGULAR_EXPRESSION "All AI behavior tree tests passed")

# 11. AI - Neural Network (MLP), PlayerBehaviorModel & Contextual Bandit RL
add_executable(NimboAiNeuralTests
    ai/AiNeuralTests.cpp)
target_link_libraries(NimboAiNeuralTests PRIVATE Nimbo::Engine)
target_compile_features(NimboAiNeuralTests PRIVATE cxx_std_20)
nimbo_copy_engine_runtime(NimboAiNeuralTests)
add_test(NAME NimboAiNeuralTests COMMAND NimboAiNeuralTests)
set_tests_properties(NimboAiNeuralTests PROPERTIES
    LABELS "AI;Neural"
    PASS_REGULAR_EXPRESSION "All AI neural tests passed")

if(NIMBO_ENABLE_COVERAGE)
    find_program(NIMBO_OPENCPPCOVERAGE_EXECUTABLE OpenCppCoverage)
    if(NOT NIMBO_OPENCPPCOVERAGE_EXECUTABLE)
        message(FATAL_ERROR
            "NIMBO_ENABLE_COVERAGE requires OpenCppCoverage in PATH.")
    endif()

    file(TO_NATIVE_PATH
        "${CMAKE_BINARY_DIR}/coverage/coverage.xml"
        NIMBO_COVERAGE_FILE_NATIVE)
    file(TO_NATIVE_PATH
        "${CMAKE_SOURCE_DIR}/src/Core"
        NIMBO_CORE_SOURCE_NATIVE)
    file(TO_NATIVE_PATH
        "${CMAKE_SOURCE_DIR}/src/Platform"
        NIMBO_PLATFORM_SOURCE_NATIVE)
    file(TO_NATIVE_PATH
        "${CMAKE_BINARY_DIR}/tests"
        NIMBO_TEST_BINARY_DIR_NATIVE)

    add_custom_target(coverage
        COMMAND ${CMAKE_COMMAND} -E make_directory
            "${CMAKE_BINARY_DIR}/coverage"
        COMMAND ${CMAKE_COMMAND} --build "${CMAKE_BINARY_DIR}"
            --config $<CONFIG>
            --target NimboCorePlatformTests
        COMMAND ${NIMBO_OPENCPPCOVERAGE_EXECUTABLE}
            --quiet
            --optimized_build
            --export_type cobertura:${NIMBO_COVERAGE_FILE_NATIVE}
            --modules "${NIMBO_TEST_BINARY_DIR_NATIVE}\\*"
            --sources "${NIMBO_CORE_SOURCE_NATIVE}"
            --sources "${NIMBO_PLATFORM_SOURCE_NATIVE}"
            -- "${CMAKE_BINARY_DIR}/tests/$<CONFIG>/NimboCorePlatformTests.exe"
        COMMAND ${CMAKE_COMMAND}
            -DCOVERAGE_FILE=${NIMBO_COVERAGE_FILE_NATIVE}
            -DMINIMUM_LINE_RATE=0.90
            -P "${CMAKE_SOURCE_DIR}/cmake/CheckCoverage.cmake"
        USES_TERMINAL)
endif()
