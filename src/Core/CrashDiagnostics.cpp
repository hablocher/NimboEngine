/**
 * @file
 * @brief Captura de falhas não tratadas e diagnóstico de pilha por plataforma.
 */
#include "nimbo/core/Logger.h"

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>

#ifdef _WIN32
#include <windows.h>
#include <dbghelp.h>
#ifdef _DEBUG
#include <crtdbg.h>
#endif
#endif

namespace nimbo::core {
namespace {

#ifdef _WIN32
LPTOP_LEVEL_EXCEPTION_FILTER filtroAnterior = nullptr;
void (*sinalAnterior)(int) = nullptr;
void (*sinalSegvAnterior)(int) = nullptr;
std::terminate_handler terminoAnterior = nullptr;

void escrever(const char* mensagem) {
    const auto saida = GetStdHandle(STD_ERROR_HANDLE);
    if (saida != INVALID_HANDLE_VALUE && saida) {
        DWORD gravados = 0;
        WriteFile(saida, mensagem, static_cast<DWORD>(std::strlen(mensagem)), &gravados, nullptr);
    }
}

void pilha() {
    void* enderecos[32]{};
    const auto quantidade = CaptureStackBackTrace(0, 32, enderecos, nullptr);
    const auto processo = GetCurrentProcess();
    SymSetOptions(SYMOPT_DEFERRED_LOADS | SYMOPT_UNDNAME | SYMOPT_LOAD_LINES);
    SymInitialize(processo, std::getenv("NIMBO_SYMBOL_PATH"), TRUE);
    for (unsigned short i = 0; i < quantidade; ++i) {
        char buffer[sizeof(SYMBOL_INFO) + MAX_SYM_NAME]{};
        auto* simbolo = reinterpret_cast<SYMBOL_INFO*>(buffer);
        simbolo->SizeOfStruct = sizeof(SYMBOL_INFO);
        simbolo->MaxNameLen = MAX_SYM_NAME;
        DWORD64 deslocamento = 0;
        char linha[512]{};
        if (SymFromAddr(processo, reinterpret_cast<DWORD64>(enderecos[i]), &deslocamento, simbolo)) {
            std::snprintf(linha, sizeof(linha), "  #%u %s + 0x%llX\n", i, simbolo->Name, deslocamento);
            IMAGEHLP_LINE64 origem{};
            origem.SizeOfStruct = sizeof(origem);
            DWORD coluna = 0;
            if (SymGetLineFromAddr64(processo, reinterpret_cast<DWORD64>(enderecos[i]), &coluna, &origem)) {
                std::snprintf(linha, sizeof(linha), "  #%u %s (%s:%lu)\n", i, simbolo->Name, origem.FileName, origem.LineNumber);
            }
        } else {
            std::snprintf(linha, sizeof(linha), "  #%u 0x%p\n", i, enderecos[i]);
        }
        escrever(linha);
    }
}

LONG WINAPI excecao(EXCEPTION_POINTERS* info) {
    char linha[256]{};
    std::snprintf(linha, sizeof(linha), "[ERRO] Falha não tratada do processo: código 0x%08lX, endereço 0x%p\n",
                  info ? info->ExceptionRecord->ExceptionCode : 0UL,
                  info ? info->ExceptionRecord->ExceptionAddress : nullptr);
    escrever(linha);
    pilha();
    ExitProcess(1);
}

void sinal(int codigo) {
    char linha[128]{};
    std::snprintf(linha, sizeof(linha), "[ERRO] Sinal fatal do processo: %d\n", codigo);
    escrever(linha);
    pilha();
    std::_Exit(1);
}

void termino() {
    escrever("[ERRO] Encerramento inesperado de C++ (exceção não tratada ou abort).\n");
    pilha();
    std::_Exit(1);
}

#ifdef _DEBUG
int __cdecl relatorioCrt(int tipo, char* mensagem, int*) {
    if (tipo == _CRT_ASSERT || tipo == _CRT_ERROR) {
        escrever("[ERRO] Diagnóstico CRT: ");
        escrever(mensagem ? mensagem : "falha sem mensagem");
        escrever("\n");
        pilha();
        std::_Exit(1);
    }
    return FALSE;
}
#endif
#endif

} // namespace

CrashDiagnostics::CrashDiagnostics() {
#ifdef _WIN32
    filtroAnterior = SetUnhandledExceptionFilter(excecao);
    sinalAnterior = std::signal(SIGABRT, sinal);
    sinalSegvAnterior = std::signal(SIGSEGV, sinal);
    terminoAnterior = std::set_terminate(termino);
#ifdef _DEBUG
    _CrtSetReportHook2(_CRT_RPTHOOK_INSTALL, relatorioCrt);
#endif
#endif
}

CrashDiagnostics::~CrashDiagnostics() {
#ifdef _WIN32
    if (filtroAnterior) SetUnhandledExceptionFilter(filtroAnterior);
    if (sinalAnterior) std::signal(SIGABRT, sinalAnterior);
    if (sinalSegvAnterior) std::signal(SIGSEGV, sinalSegvAnterior);
    if (terminoAnterior) std::set_terminate(terminoAnterior);
#ifdef _DEBUG
    _CrtSetReportHook2(_CRT_RPTHOOK_REMOVE, relatorioCrt);
#endif
#endif
}

} // namespace nimbo::core
