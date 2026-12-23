# Compilação

## Requisitos

- CMake 3.25 ou superior;
- Compilador C++20;
- SDK do Ogre configurado pelo módulo `NimboOgre`;
- Visual Studio 2022 no Windows;
- Doxygen apenas quando a documentação for gerada localmente.

## Build normal

```powershell
cmake -S . -B build
cmake --build build --config Debug --parallel
```

## Build da documentação

Com Doxygen instalado:

```powershell
cmake -S . -B build -DNIMBO_BUILD_DOCUMENTATION=ON
cmake --build build --target docs --config Debug
```

Se o SDK do Ogre não estiver instalado, use o modo somente documentação:

```powershell
cmake -S . -B build-docs `
  -DNIMBO_BUILD_DOCUMENTATION=ON `
  -DNIMBO_DOCUMENTATION_ONLY=ON
cmake --build build-docs --target docs --config Debug
```

O site HTML será gerado em:

```text
build/docs/html/index.html
```

Os arquivos gerados não são versionados. O diretório `build/docs/` está no
`.gitignore`.
