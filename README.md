# Nimbo Engine

Engine 3D modular em **C++20**, **CMake**, **Ogre 3D**, **Jolt Physics**, **SDL2**, **BehaviorTree.CPP v4**, **Eigen3** e **Lua 5.4**, projetada para jogos de tiro em primeira pessoa (*Retro-FPS / Boomer Shooter*) com fronteiras estritas entre o núcleo reutilizável e os projetos de jogo.

---

## Arquitetura e Módulos (`src/`)

A engine compila em uma única biblioteca compartilhada (`NimboEngine.dll`/`.lib` no Windows, `libNimboEngine.so` no Linux) e exporta o pacote CMake `NimboEngine` (`Nimbo::Engine`):

- `NimboCore`: logging, relógio, barramento de eventos (`EventBus`) e VFS (`AssetManager` com suporte a arquivos soltos e pacotes `.zip`).
- `NimboPlatform`: janelas, caminhos do sistema operacional e informações de plataforma.
- `NimboInput`: entrada agnóstica por ações e eixos (teclado, mouse e gamepads via SDL2).
- `NimboAudio`: abstração de áudio, roteador de eventos de destruição e decodificador nativo de MP3 (`dr_mp3`) + WAV.
- `NimboPhysics`: matemática vetorial, contratos de mundo rígido (`IRigidBodyWorld`) e backend **Jolt Physics** (opcional via `NIMBO_USE_JOLT`).
- `NimboWorld`: formato de mapa (`MapDefinition`), parser/serializador nativo `.map` do **TrenchBroom** (`MapFormatTrenchBroom`), triangulação de *brushes* convexos, `MapSceneBuilder` e registro de fábricas de entidades.
- `NimboGameplay`: controlador FPS (`FpsCharacterController`), travessia (rampas, *step-up*, escadas verticais, agachamento, teto, voo, teletransporte), corrida com estamina, balística (hitscan/projétil), *weapon motion*, traçantes, destruição por materiais, ciclo de dia/noite com Sol/Lua e gatilhos de mapa (`trigger_script`).
- `NimboScripting`: runtime **Lua 5.4.7** em sandbox (sem `io`/`os`/`package`/`debug`), limites de memória e instruções, callbacks nativos e handles opacos.
- `NimboAI`: gerador determinístico (`DeterministicRng`), percepção visual e acústica, *steering behaviors*, combate preditivo, **BehaviorTree.CPP v4** (com ativos XML editáveis no Groot2) e camada neural online (`NeuralNetwork`, `PlayerBehaviorModel`, `TacticalBanditPolicy`).
- `NimboPersistence`: armazenamento atômico versionado (`FileSaveStore`, `MemorySaveStore`, `SaveRestore`) e persistência de estado físico/neural.
- `NimboNetworking`: contratos de sessão e replicação de eventos de destruição.
- `NimboRenderer` e `NimboRendererOgre`: contratos gráficos independentes de backend (`IRenderer`, `IScene`, `ISceneNode`, `ISceneObject` com animações esqueléticas, `IHud`, `ILightingSystem`) e backend concreto **Ogre 3D** (opcional via `NIMBO_USE_OGRE`).

---

## Demo de Referência (`demos/GameFPS`)

O repositório inclui a demo técnica simples **`GameFPS`**, uma arena geométrica que demonstra o consumo exclusivo dos contratos públicos da `NimboEngine` sem qualquer dependência interna.

---

## Pré-requisitos

- **Windows** com Visual Studio 2022 (MSVC C++20) ou **Linux** com GCC/Clang C++20
- **CMake >= 3.25**
- **Ogre 3D SDK 14.x** (informado via `-DNIMBO_OGRE_ROOT=...` ou `CMAKE_PREFIX_PATH`, opcional se `-DNIMBO_USE_OGRE=OFF`)
- **Python 3** (para testes de fronteira arquitetural e ferramentas de validação Blender/glTF)
- **Doxygen** (opcional, para gerar a documentação HTML da API)

---

## Como Compilar e Testar

```powershell
# 1. Configurar
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DNIMBO_OGRE_ROOT="G:\CMake-Builds\Ogre"

# 2. Compilar a Engine, ferramentas, demo GameFPS e testes
cmake --build build --config Debug --parallel

# 3. Executar todos os testes automatizados
ctest --test-dir build -C Debug --output-on-failure
```

Para executar a demo técnica `GameFPS`:

```powershell
.\build\demos\GameFPS\Debug\NimboGameFPSDemo.exe
```

Para compilar a engine sem Ogre ou sem Jolt (validação de desacoplamento):

```powershell
cmake -S . -B build-headless -DNIMBO_USE_OGRE=OFF -DNIMBO_USE_JOLT=OFF
cmake --build build-headless --config Debug --target NimboEngine
```

---

## Consumindo a `NimboEngine` em um Projeto de Jogo Externo

A build da `NimboEngine` exporta automaticamente `NimboEngineConfig.cmake` e `NimboEngineTargets.cmake` em `build/` (e também suporta `cmake --install build --prefix <sdk_dir>`):

```cmake
cmake_minimum_required(VERSION 3.25)
project(MeuJogo LANGUAGES CXX)

find_package(NimboEngine REQUIRED CONFIG)

add_executable(MeuJogo src/main.cpp)
target_link_libraries(MeuJogo PRIVATE Nimbo::Engine)
target_compile_features(MeuJogo PRIVATE cxx_std_20)

# Copia automaticamente NimboEngine.dll/.so, dependências de runtime e assets/
nimbo_setup_demo_runtime(MeuJogo "${CMAKE_CURRENT_SOURCE_DIR}/assets")
```

Ao configurar o jogo externo, informe o diretório da engine (ou coloque-o como repositório irmão no workspace):

```powershell
cmake -S . -B build -DNimboEngine_DIR="E:/Code/CPP/Nimbo/NimboEngine/build"
```

---

## Documentação da API (Doxygen)

```powershell
cmake -S . -B build-docs -DNIMBO_BUILD_DOCUMENTATION=ON -DNIMBO_DOCUMENTATION_ONLY=ON -DNIMBO_BUILD_TESTS=OFF -DNIMBO_USE_JOLT=OFF
cmake --build build-docs --target docs --config Debug
```

A documentação HTML gerada fica em `build/docs/html/index.html`.

---

## Licenciamento

O código e os materiais próprios deste repositório são disponibilizados sob a [PolyForm Noncommercial License 1.0.0](LICENSE). Consulte [NOTICE](NOTICE) e [COMMERCIAL.md](COMMERCIAL.md) para informações sobre atribuição e licenciamento comercial separado.
