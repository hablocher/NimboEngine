# Testes

## Configuração

```powershell
cmake -S . -B build -DNIMBO_BUILD_TESTS=ON
```

## Compilação

```powershell
cmake --build build --config Debug --parallel
```

## Execução

```powershell
ctest --test-dir build -C Debug --output-on-failure
```

Os testes cobrem contratos de arquitetura, gameplay, persistência,
replicação, física determinística e o adaptador Jolt sem abrir uma janela
gráfica.
