#pragma once

/**
 * @file Export.h
 * @brief Macros de exportação/importação de símbolos da biblioteca dinâmica NimboEngine (DLL/SO).
 * @see https://learn.microsoft.com/cpp/build/exporting-from-a-dll
 */

#if defined(_WIN32) || defined(__CYGWIN__)
    #if defined(NIMBO_ENGINE_STATIC)
        #define NIMBO_API
    #elif defined(NIMBO_ENGINE_EXPORTS)
        #define NIMBO_API __declspec(dllexport)
    #else
        #define NIMBO_API __declspec(dllimport)
    #endif
#elif defined(__GNUC__) && __GNUC__ >= 4
    #define NIMBO_API __attribute__((visibility("default")))
#else
    #define NIMBO_API
#endif

