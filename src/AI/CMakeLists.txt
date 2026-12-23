target_sources(NimboEngine PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/BehaviorTreeBotAi.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/neural/NeuralNetwork.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/neural/PlayerBehaviorModel.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/neural/TacticalBanditPolicy.cpp")

target_include_directories(NimboEngine PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>")

target_include_directories(NimboEngine SYSTEM PUBLIC
    "$<BUILD_INTERFACE:${eigen3_SOURCE_DIR}>"
    "$<BUILD_INTERFACE:${behaviortreecpp_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>"
    "$<INSTALL_INTERFACE:include/eigen3>")

target_compile_definitions(NimboEngine PUBLIC EIGEN_MAX_ALIGN_BYTES=32 EIGEN_MALLOC_ALREADY_ALIGNED=0)

target_link_libraries(NimboEngine PRIVATE BT::behaviortree_cpp)

add_library(NimboAI INTERFACE)
target_link_libraries(NimboAI INTERFACE NimboEngine)
add_library(Nimbo::AI ALIAS NimboEngine)
