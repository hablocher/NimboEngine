# Criando um jogo externo com a NimboEngine

A **NimboEngine** foi estruturada para ser consumida como dependência externa via CMake (`find_package`). O repositório do jogo mantém seus próprios assets, regras de negócio, scripts Lua e mapas, sem alterar o núcleo da engine.

## 1. Estrutura recomendada

```text
MeuWorkspace/
├── NimboEngine/          # Repositório público da engine (com pasta build/ ou install/)
└── MeuJogo/              # Repositório independente do jogo
    ├── CMakeLists.txt
    ├── src/
    ├── assets/
    └── tests/
```

## 2. Exemplo mínimo de `CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.25)
project(MeuJogo LANGUAGES CXX)

if(NOT TARGET Nimbo::Engine)
    if(NOT NimboEngine_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../NimboEngine/build/NimboEngineConfig.cmake")
        set(NimboEngine_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../NimboEngine/build" CACHE PATH "Diretório do pacote NimboEngine")
    endif()
    find_package(NimboEngine REQUIRED CONFIG)
endif()

add_executable(MeuJogo src/main.cpp)
target_link_libraries(MeuJogo PRIVATE Nimbo::Engine)
target_compile_features(MeuJogo PRIVATE cxx_std_20)

# Copia DLLs/SOs da engine, dependências e a pasta assets/ do jogo para o diretório de saída.
nimbo_setup_demo_runtime(MeuJogo "${CMAKE_CURRENT_SOURCE_DIR}/assets")
```

## 3. Compilação e execução

```powershell
# 1. Compile a NimboEngine (uma vez ou após atualizar a engine)
cmake -S NimboEngine -B NimboEngine/build -G "Visual Studio 17 2022" -A x64 -DNIMBO_OGRE_ROOT="C:/caminho/Ogre"
cmake --build NimboEngine/build --config Debug --parallel

# 2. Compile e execute o jogo externo
cmake -S MeuJogo -B MeuJogo/build -G "Visual Studio 17 2022" -A x64
cmake --build MeuJogo/build --config Debug --parallel
.\MeuJogo\build\Debug\MeuJogo.exe
```

## 4. Boas práticas de isolamento

- Nunca inclua cabeçalhos do Ogre ou do Jolt diretamente no jogo; use apenas os contratos em `nimbo/renderer/`, `nimbo/physics/`, `nimbo/gameplay/`, `nimbo/world/` e `nimbo/scripting/`.
- Mantenha mapas TrenchBroom (`.map`), scripts Lua sandboxed (`.lua`), modelos 3D, texturas e áudios exclusivamente dentro da pasta `assets/` do seu jogo.
- Todos os callbacks específicos do jogo (chefes, missões, poderes, HUD e arsenal) devem ser injetados via `FpsAppEnvironmentConfig`.
