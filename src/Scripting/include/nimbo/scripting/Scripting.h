#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace nimbo::scripting {

/// Identificador opaco de entidade; só valores registrados podem cruzar a fronteira Lua/C++.
struct ScriptHandle {
    std::uint64_t value{0};
    bool operator==(const ScriptHandle&) const = default;
};

/// Tabela de valores convertida entre C++ e Lua.
struct ScriptTable;
using ScriptValue = std::variant<std::monostate, bool, double, std::string, ScriptHandle,
                                 std::shared_ptr<ScriptTable>>;
struct ScriptTable {
    std::map<std::string, ScriptValue> fields{};
};
/// Argumentos posicionais de uma chamada de script.
using ScriptArguments = std::vector<ScriptValue>;
/// Callback nativo exposto ao script; exceções são convertidas em erro Lua.
using ScriptFunction = std::function<ScriptValue(const ScriptArguments&)>;

/// Resultado de execução com erro próprio e primeiro valor retornado pelo script.
struct ScriptResult {
    bool succeeded{false};
    std::string error{};
    ScriptValue value{};
};

/// Limites por estado Lua e por chamada; valores inválidos são rejeitados pelo runtime.
struct ScriptLimits {
    /// Memória total do estado Lua; mínimo de 64 KiB.
    std::size_t memoryBytes{8U * 1024U * 1024U};
    /// Orçamento por execução/chamada; o hook verifica blocos de 1.000 instruções.
    int instructions{100000};
};

/**
 * @brief Contrato agnóstico de execução de scripts.
 * O runtime concreto controla sandbox, memória e instruções; a aplicação registra handles e callbacks.
 * @see https://www.lua.org/manual/5.4/manual.html
 */
class IScriptRuntime {
public:
    virtual ~IScriptRuntime() = default;
    /// Compila e executa um bloco de código no estado persistente.
    virtual ScriptResult execute(std::string_view script) = 0;
    /// Chama uma função global já definida no estado persistente.
    virtual ScriptResult invoke(std::string_view name, const ScriptArguments& arguments = {}) = 0;
    /// Publica uma função C++ no ambiente do script.
    virtual bool registerFunction(std::string_view name, ScriptFunction function) = 0;
    /// Apenas handles registrados podem atravessar a fronteira Lua/C++.
    virtual bool registerHandle(ScriptHandle handle) = 0;
    /// Revoga um handle previamente registrado.
    virtual bool unregisterHandle(ScriptHandle handle) = 0;
};

/// Cria o backend Lua padrão com os limites informados.
std::unique_ptr<IScriptRuntime> createLuaRuntime(const ScriptLimits& limits = {});

} // namespace nimbo::scripting
