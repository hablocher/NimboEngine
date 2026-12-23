# Ferramentas reutilizáveis de gameplay e subsistema especializado de FPS.
target_sources(NimboEngine PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Destruction.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Traversal.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/DebrisManager.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/fps/FpsCharacterController.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/fps/FpsProjectileController.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/fps/FpsInputBridge.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/fps/FpsWeaponPresenter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/fps/FpsProjectilePresenter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/fps/FpsHudPresenter.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/fps/FpsGame.cpp")

target_include_directories(NimboEngine PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>")

add_library(NimboGameplay INTERFACE)
target_link_libraries(NimboGameplay INTERFACE NimboEngine)
add_library(Nimbo::Gameplay ALIAS NimboEngine)
