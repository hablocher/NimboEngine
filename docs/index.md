# Nimbo Engine

Documentação técnica da engine 3D FPS modular **Nimbo Engine**.

## Visão geral

A engine é organizada em módulos C++20 com as seguintes fronteiras:

- `NimboCore`: contratos básicos, relógio, eventos, logging e sistema de arquivos virtuais (`AssetManager` / VFS com suporte a ZIP e autodescoberta);
- `NimboInput`: subsistema agnóstico de entrada com mapeamento de ações e eixos, suporte a teclado, mouse e controles via SDL2;
- `NimboGameplay`: travessia cinemática (rampas, degraus step-up, escadas verticais, agachamento), salto com colisão no teto, teletransporte, voo, balística (hitscan e projétil), recuo procedural (weapon motion), traçantes e destruição por materiais;
- `NimboWorld`: representação de mundo (`MapDefinition`), suporte nativo ao editor TrenchBroom (`MapFormatTrenchBroom` para arquivos `.map`), triangulação de brushes convexos e carregador JSON (`MapLoader`);
- `NimboPhysics`: contratos físicos (`Vector3`, normalização angular) e adaptador Jolt Physics (`IRigidBodyWorld`);
- `NimboRenderer`: contratos independentes de backend gráfico (`IRenderer`, `IScene`, `ISceneNode`, `IHud`, `IParticleSystem`, `IGameApp`);
- `NimboRendererOgre`: backend concreto Ogre 3D com Direct3D 11, RTSS e malhas customizadas procedurais;
- `NimboPersistence`: armazenamento atômico (`FileSaveStore`) e coordenador transacional de sessão e física;
- `NimboAudio`: roteamento de eventos de destruição e backend de áudio;
- `NimboNetworking`: contrato de sessão e replicação de eventos de destruição; sem backend multiplayer;
- `NimboScripting`: runtime Lua 5.4 com sandbox, limites e handles opacos;
- módulos de plataforma e IA.

A demo técnica **GameFPS** (`demos/GameFPS/`) consome exclusivamente os contratos da engine para validação de cenários, armas, áudio e física Jolt. Ela não compõe o núcleo reutilizável da engine e serve como exemplo mínimo de integração.

Consulte a [Visão da arquitetura](architecture/overview.md) para os limites
entre as tools reutilizáveis e os componentes exclusivos da demo.

## Documentação disponível

- [Visão da arquitetura](architecture/overview.md)
- [Como compilar](guides/building.md)
- [Como executar os testes](guides/testing.md)
- [Como criar um jogo externo](guides/external_game.md)
- [Adoção do Jolt Physics](decisions/0001-adocao-do-jolt.md)

## API

As classes e contratos públicos da engine em `src/` e da demo em `demos/`
são extraídos pelo Doxygen. As implementações também são indexadas para
facilitar a navegação durante o desenvolvimento.

## Como estudar os conceitos

- [Scene graph](https://en.wikipedia.org/wiki/Scene_graph): hierarquia de nós e transformações.
- [Game loop](https://gameprogrammingpatterns.com/game-loop.html): ciclo de atualização e renderização.
- [Lua 5.4](https://www.lua.org/manual/5.4/manual.html): API C, pilha e execução protegida.
- [Finite-state machine](https://en.wikipedia.org/wiki/Finite-state_machine): estados e transições de IA.
- [Serialization](https://en.wikipedia.org/wiki/Serialization): persistência e troca de dados.
