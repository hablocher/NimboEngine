/** @file
 * @brief Ponto de entrada do executável técnico GameFPS. */
#include "GameFpsApp.h"
#include "nimbo/renderer/AppRunner.h"

/// Ponto de entrada da demo técnica de treinamento.
int main() {
    return nimbo::renderer::runGameApp<nimbo::gamefps::GameFpsApp>("Nimbo Engine - GameFPS Demo");
}
