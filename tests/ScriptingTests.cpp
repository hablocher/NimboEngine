#include "nimbo/scripting/Scripting.h"

#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void verificar(bool condicao, const char* mensagem) {
    if (!condicao) throw std::runtime_error(mensagem);
}

} // namespace

int main() {
    try {
        auto runtime = nimbo::scripting::createLuaRuntime();
        auto resultado = runtime->execute("return 2 + 3");
        verificar(resultado.succeeded && std::get<double>(resultado.value) == 5, "Lua deve executar expressões");
        verificar(runtime->execute("local x = 7; function dobrar(v) return v * 2 end").succeeded, "Lua deve preservar estado");
        resultado = runtime->invoke("dobrar", {4.0});
        verificar(resultado.succeeded && std::get<double>(resultado.value) == 8, "Lua deve chamar funções globais");
        resultado = runtime->execute("return os");
        verificar(resultado.succeeded && std::holds_alternative<std::monostate>(resultado.value), "Biblioteca os deve estar bloqueada");
        verificar(!runtime->execute("return io.open('x')").succeeded, "Biblioteca io deve estar bloqueada");
        verificar(!runtime->execute("error('falha esperada')").succeeded, "Erros Lua devem ser retornados");
        verificar(!runtime->invoke("ausente").succeeded, "Funções inexistentes devem falhar");
        verificar(runtime->registerFunction("somar", [](const auto& args) {
            return std::get<double>(args.at(0)) + std::get<double>(args.at(1));
        }), "Função nativa deve ser registrada");
        resultado = runtime->execute("return somar(3, 4)");
        verificar(resultado.succeeded && std::get<double>(resultado.value) == 7, "Lua deve chamar funções nativas");
        nimbo::scripting::ScriptHandle handle{42};
        verificar(runtime->registerHandle(handle), "Handle deve ser registrado");
        verificar(runtime->registerFunction("validar", [](const auto& args) {
            return std::get<nimbo::scripting::ScriptHandle>(args.at(0)).value == 42;
        }), "Validador de handle deve ser registrado");
        resultado = runtime->invoke("validar", {handle});
        verificar(resultado.succeeded && std::get<bool>(resultado.value), "Handle registrado deve chegar ao callback");
        verificar(!runtime->invoke("validar", {nimbo::scripting::ScriptHandle{99}}).succeeded, "Handle não registrado deve ser rejeitado");
        verificar(runtime->execute("function id(e) return e:id() end").succeeded, "Handle deve expor método opaco");
        resultado = runtime->invoke("id", {handle});
        verificar(resultado.succeeded && std::get<double>(resultado.value) == 42, "Método de handle deve funcionar");
        verificar(runtime->unregisterHandle(handle), "Handle deve ser removido");
        verificar(!runtime->invoke("id", {handle}).succeeded, "Handle removido deve ser rejeitado");
        auto tabela = std::make_shared<nimbo::scripting::ScriptTable>();
        tabela->fields["vida"] = 25.0;
        verificar(runtime->execute("function vida(t) return t.vida end").succeeded, "Função de tabela deve carregar");
        resultado = runtime->invoke("vida", {tabela});
        verificar(resultado.succeeded && std::get<double>(resultado.value) == 25, "Tabelas devem cruzar a API");
        verificar(runtime->execute("local t={}; t.self=t; return t").succeeded, "Tabelas cíclicas devem ser limitadas");
        verificar(!runtime->invoke("somar", {1.0}).succeeded, "Argumentos nativos inválidos devem retornar erro");
        auto limitado = nimbo::scripting::createLuaRuntime({1024U * 1024U, 10000});
        verificar(!limitado->execute("while true do end").succeeded, "Loop infinito deve ser interrompido");
        verificar(limitado->execute("return 1").succeeded, "Runtime deve recuperar após limite de instruções");
        auto memoria = nimbo::scripting::createLuaRuntime({64U * 1024U, 100000});
        verificar(!memoria->execute("return string.rep('a', 1000000)").succeeded, "Limite de memória deve ser aplicado");
        verificar(memoria->execute("return 1").succeeded, "Runtime deve recuperar após limite de memória");
        std::cout << "NimboScriptingTests: OK\n";
        return 0;
    } catch (const std::exception& erro) {
        std::cerr << erro.what() << '\n';
        return 1;
    }
}
