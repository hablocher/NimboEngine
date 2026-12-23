# Decisão 0001: adoção do Jolt Physics

## Contexto

A engine precisava de corpos rígidos, raycasts, gravidade, colisões e
restituição por material. A física simplificada era suficiente para os
primeiros protótipos, mas não deveria continuar como base da engine.

## Decisão

Adotar Jolt Physics como biblioteca de física, integrada pelo módulo
`NimboPhysics` e obtida pelo CMake via `FetchContent`.

## Consequências

- O Jolt fornece corpos rígidos, colisões e raycasts;
- O renderer Ogre permanece responsável somente pela apresentação;
- O gameplay recebe resultados físicos por contratos explícitos;
- A execução inicial usa o job system single-threaded para facilitar a
  validação determinística;
- A licença MIT do Jolt é compatível com o projeto;
- O ParticleFX continua separado, pois é um sistema visual de partículas e
  não um simulador de corpos rígidos.
