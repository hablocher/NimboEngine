#include "nimbo/scripting/Scripting.h"

#include <lua.hpp>

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

namespace nimbo::scripting {
namespace {

/// Nome da metatabela usada para reconhecer userdata de entidades.
constexpr char kHandleType[] = "nimbo.handle";

/// Contabilidade compartilhada com o alocador de Lua.
struct Memoria {
    std::size_t limite{};
    std::size_t usada{};
    bool excedida{false};
};

/** Alocador de Lua: contabiliza blocos e rejeita crescimento além do limite. */
void* alocar(void* dado, void* ponteiro, std::size_t antigo, std::size_t novo) {
    auto& memoria = *static_cast<Memoria*>(dado);
    if (novo == 0) {
        if (ponteiro) {
            memoria.usada -= std::min(memoria.usada, antigo);
            std::free(ponteiro);
        }
        return nullptr;
    }
    const auto atual = ponteiro ? antigo : 0;
    if (novo > memoria.limite || memoria.usada - std::min(memoria.usada, atual) > memoria.limite - novo) {
        memoria.excedida = true;
        return nullptr;
    }
    auto* resultado = std::realloc(ponteiro, novo);
    if (resultado) {
        memoria.usada -= std::min(memoria.usada, atual);
        memoria.usada += novo;
    }
    return resultado;
}

/**
 * @brief Implementação Lua 5.4 com sandbox e limites por chamada.
 * @see https://www.lua.org/manual/5.4/manual.html#4.7
 */
class LuaRuntime final : public IScriptRuntime {
public:
    explicit LuaRuntime(const ScriptLimits& limites)
        : memoria_{limites.memoryBytes, 0, false}, limiteInstrucoes_(limites.instructions) {
        if (limites.memoryBytes < 64U * 1024U || limites.instructions <= 0) {
            throw std::runtime_error("Limites Lua inválidos: mínimo de 64 KiB e instruções positivas.");
        }
        estado_ = lua_newstate(alocar, &memoria_);
        if (!estado_) throw std::runtime_error("Não foi possível criar o runtime Lua.");
        luaL_openlibs(estado_);
        for (const char* nome : {"io", "os", "package", "debug", "coroutine", "require", "dofile",
                                  "loadfile", "load", "collectgarbage", "getmetatable", "setmetatable",
                                  "rawget", "rawset", "rawequal", "print"}) {
            lua_pushnil(estado_);
            lua_setglobal(estado_, nome);
        }
        for (const char* nome : {"random", "randomseed"}) {
            lua_getglobal(estado_, "math");
            lua_pushnil(estado_);
            lua_setfield(estado_, -2, nome);
            lua_pop(estado_, 1);
        }
        lua_getglobal(estado_, "string");
        lua_pushnil(estado_);
        lua_setfield(estado_, -2, "dump");
        lua_pop(estado_, 1);
        luaL_newmetatable(estado_, kHandleType);
        lua_pushcfunction(estado_, indiceHandle);
        lua_setfield(estado_, -2, "__index");
        lua_pushcfunction(estado_, textoHandle);
        lua_setfield(estado_, -2, "__tostring");
        lua_pop(estado_, 1);
    }

    ~LuaRuntime() override { lua_close(estado_); }

    /// Compila e executa código protegido por lua_pcall.
    ScriptResult execute(std::string_view script) override {
        if (script.empty()) return {false, "Script Lua vazio.", {}};
        iniciar();
        if (luaL_loadbuffer(estado_, script.data(), script.size(), "script") != LUA_OK) return erro();
        if (lua_pcall(estado_, 0, LUA_MULTRET, 0) != LUA_OK) return erro();
        return resultado();
    }

    /// Resolve uma função global e converte os argumentos para a pilha Lua.
    ScriptResult invoke(std::string_view nome, const ScriptArguments& argumentos) override {
        if (nome.empty() || nome.find('.') != std::string_view::npos) return {false, "Nome de função Lua inválido.", {}};
        iniciar();
        lua_getglobal(estado_, std::string(nome).c_str());
        if (!lua_isfunction(estado_, -1)) {
            lua_pop(estado_, 1);
            return {false, "Função Lua não encontrada: " + std::string(nome), {}};
        }
        for (const auto& valor : argumentos) {
            if (!empilhar(valor)) return {false, "Handle Lua inválido.", {}};
        }
        if (lua_pcall(estado_, static_cast<int>(argumentos.size()), LUA_MULTRET, 0) != LUA_OK) return erro();
        return resultado();
    }

    /// Registra uma closure C com upvalues para o runtime e nome do callback.
    bool registerFunction(std::string_view nome, ScriptFunction funcao) override {
        if (nome.empty() || nome.find('.') != std::string_view::npos || !funcao) return false;
        const std::string chave(nome);
        funcoes_[chave] = std::move(funcao);
        lua_pushlightuserdata(estado_, this);
        lua_pushlstring(estado_, chave.data(), chave.size());
        lua_pushcclosure(estado_, chamar, 2);
        lua_setglobal(estado_, chave.c_str());
        return true;
    }

    bool registerHandle(ScriptHandle handle) override {
        if (!handle.value) return false;
        handles_.insert(handle.value);
        return true;
    }

    bool unregisterHandle(ScriptHandle handle) override { return handles_.erase(handle.value) != 0; }

private:
    static int indiceHandle(lua_State* estado) {
        if (!lua_isuserdata(estado, 1) || !lua_isstring(estado, 2)) return 0;
        const char* nome = lua_tostring(estado, 2);
        if (std::string_view(nome) != "id") return 0;
        lua_pushcfunction(estado, idHandle);
        return 1;
    }

    static int idHandle(lua_State* estado) {
        auto* valor = static_cast<std::uint64_t*>(luaL_checkudata(estado, 1, kHandleType));
        lua_pushinteger(estado, static_cast<lua_Integer>(*valor));
        return 1;
    }

    static int textoHandle(lua_State* estado) {
        lua_pushliteral(estado, "handle opaco");
        return 1;
    }

    /// Ponte entre Lua e callback nativo; exceções C++ viram erro Lua.
    static int chamar(lua_State* estado) {
        auto* runtime = static_cast<LuaRuntime*>(lua_touserdata(estado, lua_upvalueindex(1)));
        const char* nome = lua_tostring(estado, lua_upvalueindex(2));
        auto it = runtime->funcoes_.find(nome);
        if (it == runtime->funcoes_.end()) return luaL_error(estado, "Função nativa não encontrada.");
        ScriptArguments argumentos;
        for (int i = 1; i <= lua_gettop(estado); ++i) {
            argumentos.push_back(runtime->ler(i));
        }
        try {
            const auto retorno = it->second(argumentos);
            if (!runtime->empilhar(retorno)) return luaL_error(estado, "Handle Lua inválido.");
        } catch (const std::exception& erro) {
            return luaL_error(estado, "%s", erro.what());
        }
        return 1;
    }

    /// Hook de instruções: interrompe loops infinitos sem bloquear o processo.
    static void limite(lua_State* estado, lua_Debug*) {
        lua_getfield(estado, LUA_REGISTRYINDEX, "nimbo.runtime");
        auto* runtime = static_cast<LuaRuntime*>(lua_touserdata(estado, -1));
        lua_pop(estado, 1);
        runtime->instrucoes_ += 1000;
        if (runtime->instrucoes_ > runtime->limiteInstrucoes_) {
            luaL_error(estado, "Limite de instruções Lua excedido.");
        }
    }

    void iniciar() {
        lua_settop(estado_, 0);
        memoria_.excedida = false;
        instrucoes_ = 0;
        lua_pushlightuserdata(estado_, this);
        lua_setfield(estado_, LUA_REGISTRYINDEX, "nimbo.runtime");
        lua_sethook(estado_, limite, LUA_MASKCOUNT, 1000);
    }

    ScriptResult erro() {
        std::string mensagem = memoria_.excedida ? "Limite de memória Lua excedido." :
            (lua_isstring(estado_, -1) ? lua_tostring(estado_, -1) : "Erro desconhecido em Lua.");
        lua_settop(estado_, 0);
        lua_sethook(estado_, nullptr, 0, 0);
        return {false, std::move(mensagem), {}};
    }

    ScriptResult resultado() {
        ScriptResult retorno{true, {}, {}};
        if (lua_gettop(estado_) > 0) retorno.value = ler(1);
        lua_settop(estado_, 0);
        lua_sethook(estado_, nullptr, 0, 0);
        return retorno;
    }

    /// Converte valores C++ para Lua e limita profundidade de tabelas.
    bool empilhar(const ScriptValue& valor, int profundidade = 0) {
        if (profundidade > 8) return false;
        if (std::holds_alternative<std::monostate>(valor)) lua_pushnil(estado_);
        else if (const auto* b = std::get_if<bool>(&valor)) lua_pushboolean(estado_, *b);
        else if (const auto* n = std::get_if<double>(&valor)) lua_pushnumber(estado_, *n);
        else if (const auto* s = std::get_if<std::string>(&valor)) lua_pushlstring(estado_, s->data(), s->size());
        else if (const auto* h = std::get_if<ScriptHandle>(&valor)) {
            if (!handles_.contains(h->value)) return false;
            auto* dado = static_cast<std::uint64_t*>(lua_newuserdatauv(estado_, sizeof(std::uint64_t), 0));
            *dado = h->value;
            luaL_getmetatable(estado_, kHandleType);
            lua_setmetatable(estado_, -2);
        } else if (const auto* t = std::get_if<std::shared_ptr<ScriptTable>>(&valor)) {
            lua_newtable(estado_);
            if (*t) {
                for (const auto& [chave, campo] : (*t)->fields) {
                    lua_pushlstring(estado_, chave.data(), chave.size());
                    if (!empilhar(campo, profundidade + 1)) return false;
                    lua_settable(estado_, -3);
                }
            }
        }
        return true;
    }

    /// Converte valores Lua para C++, incluindo handles registrados e tabelas acíclicas.
    ScriptValue ler(int indice, int profundidade = 0) const {
        if (profundidade > 8) return {};
        if (lua_isboolean(estado_, indice)) return lua_toboolean(estado_, indice) != 0;
        if (lua_isinteger(estado_, indice)) return static_cast<double>(lua_tointeger(estado_, indice));
        if (lua_isnumber(estado_, indice)) return lua_tonumber(estado_, indice);
        if (lua_isstring(estado_, indice)) return std::string(lua_tostring(estado_, indice));
        if (lua_isuserdata(estado_, indice)) {
            auto* dado = static_cast<std::uint64_t*>(luaL_testudata(estado_, indice, kHandleType));
            if (dado && handles_.contains(*dado)) return ScriptHandle{*dado};
        }
        if (lua_istable(estado_, indice)) {
            auto tabela = std::make_shared<ScriptTable>();
            const int absoluto = lua_absindex(estado_, indice);
            lua_pushnil(estado_);
            while (lua_next(estado_, absoluto)) {
                if (lua_isstring(estado_, -2)) tabela->fields[lua_tostring(estado_, -2)] = ler(-1, profundidade + 1);
                lua_pop(estado_, 1);
            }
            return tabela;
        }
        return {};
    }

    Memoria memoria_;
    int limiteInstrucoes_;
    int instrucoes_{0};
    lua_State* estado_{nullptr};
    std::unordered_map<std::string, ScriptFunction> funcoes_;
    std::unordered_set<std::uint64_t> handles_;
};

} // namespace

std::unique_ptr<IScriptRuntime> createLuaRuntime(const ScriptLimits& limits) {
    return std::make_unique<LuaRuntime>(limits);
}

} // namespace nimbo::scripting
