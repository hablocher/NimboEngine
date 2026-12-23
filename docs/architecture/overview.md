# Visão da arquitetura

## Limites dos módulos

Os contratos da engine não dependem de Ogre. O GameFPS é uma demo técnica
separada que recebe esses contratos e projeta seu estado em objetos visuais.
A física é acessada por `NimboPhysics`.

```text
NimboCore ---------> AssetManager (VFS / ZIP / autolocalização)
NimboInput --------> KeyCode / InputMap / InputManager (ações e eixos agnósticos, Gamepads SDL2)
NimboGameplay -----> Balística, Weapon Motion, Tracers, Character Controller, Agachamento (Ctrl), Travessia e Tetos
NimboWorld --------> MapLoader / MapFormatTrenchBroom / EntityFactoryRegistry / Mapas TrenchBroom .map
NimboPhysics ------> Jolt Physics / IRigidBodyWorld
NimboPersistence --> SaveRestore / FileSaveStore
NimboRenderer -----> Contratos de Renderização (IRenderer, IScene, IHud, IGameApp, Malhas Customizadas)
NimboRendererOgre -> Backend Ogre 3D
      ^
      |
GameFPS e projetos externos compõem os módulos da engine e carregam arquivos nativos .map do TrenchBroom
```

## Simulação

Na demo, `FpsGame` mantém a simulação lógica, os estados dos NPCs, armas e
dano, publicando eventos genéricos de destruição. Quando a cena usa física externa, o
Jolt calcula movimento e colisões; a demo recebe os resultados relevantes para
aplicar dano ou expirar entidades.

## Apresentação e Aplicação

`NimboRendererOgre` fornece o backend de janela Ogre, câmera, viewport e loop de renderização
para qualquer jogo através dos contratos agnósticos de `NimboRenderer`. A aplicação da demo
é encapsulada em `GameFpsApp`, que implementa `renderer::IGameApp` e `renderer::IInputListener`:

| Componente | Responsabilidade |
| --- | --- |
| `GameFpsApp` | Orquestra a aplicação da demo, consome `InputManager` para ações semânticas, atualiza HUD e cena. |
| `GameFpsJoltDebrisPersistence` | Serializa e restaura o sidecar `NIMBO_JOLT_DEBRIS` dos fragmentos Jolt. |
| `training_arena.map` | Definição de mapa e entidades no formato TrenchBroom, carregada via `MapLoader` e `AssetManager`. |

Esses componentes permanecem na demo porque representam a composição e a UX
do GameFPS; não são API obrigatória nem dependência dos módulos em `src/`.

## Física

`JoltPhysicsWorld` encapsula a inicialização global do Jolt, corpos rígidos,
raycasts, gravidade, atrito, restituição e diagnóstico de assertions. Os
corpos Jolt são convertidos em posições visuais pelo renderer.

## Persistência e eventos

`NimboPersistence` oferece `SaveRestore`, um envelope versionado, e
`FileSaveStore`, um armazenamento atômico. `FpsGameSave` é apenas o adaptador
da demo: grava `NIMBO_SAVE game-fps 4` e mantém leitura dos saves legados
`NIMBO_FPS_SAVE` das versões 1 a 3. O sidecar físico continua separado para
que o estado lógico não dependa do renderer ou de Jolt. Eventos de destruição
são consumidos pelos roteadores de áudio, navegação e rede sem acoplamento com
`FpsGame`.
