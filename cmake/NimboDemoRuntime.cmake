# Helper CMake para empacotamento de runtime da NimboEngine (DLL/SO + Ogre/SDL2) e de projetos consumidores (Demos/Jogos).

function(nimbo_stage_engine_runtime engine_target)
    if(NOT WIN32)
        return()
    endif()

    file(GENERATE
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/plugins-$<CONFIG>.cfg"
        CONTENT "Plugin=$<TARGET_FILE_BASE_NAME:${NIMBO_OGRE_RENDER_SYSTEM_TARGET}>\nPlugin=$<TARGET_FILE_BASE_NAME:Codec_STBI>\nPlugin=$<TARGET_FILE_BASE_NAME:Plugin_ParticleFX>\n")

    add_custom_command(TARGET ${engine_target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy -t "$<TARGET_FILE_DIR:${engine_target}>"
            $<TARGET_RUNTIME_DLLS:${engine_target}>
            $<TARGET_FILE:${NIMBO_OGRE_RENDER_SYSTEM_TARGET}>
            $<TARGET_FILE:Codec_STBI>
            $<TARGET_FILE:Plugin_ParticleFX>
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${OGRE_PLUGIN_DIR}/SDL2.dll"
            "$<TARGET_FILE_DIR:${engine_target}>/SDL2.dll"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_BINARY_DIR}/plugins-$<CONFIG>.cfg"
            "$<TARGET_FILE_DIR:${engine_target}>/plugins.cfg"
        COMMAND_EXPAND_LISTS)

    if(NIMBO_OGRE_RUNTIME_ROOT AND EXISTS "${NIMBO_OGRE_RUNTIME_ROOT}/bin/debug/freetyped.dll")
        add_custom_command(TARGET ${engine_target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${NIMBO_OGRE_RUNTIME_ROOT}/bin/debug/freetyped.dll"
                "$<TARGET_FILE_DIR:${engine_target}>/freetyped.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${NIMBO_OGRE_RUNTIME_ROOT}/bin/debug/bz2d.dll"
                "$<TARGET_FILE_DIR:${engine_target}>/bz2d.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${NIMBO_OGRE_RUNTIME_ROOT}/bin/debug/libpng16d.dll"
                "$<TARGET_FILE_DIR:${engine_target}>/libpng16d.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${NIMBO_OGRE_RUNTIME_ROOT}/bin/debug/zd.dll"
                "$<TARGET_FILE_DIR:${engine_target}>/zd.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${NIMBO_OGRE_RUNTIME_ROOT}/bin/debug/z.dll"
                "$<TARGET_FILE_DIR:${engine_target}>/z.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${NIMBO_OGRE_RUNTIME_ROOT}/bin/debug/jpeg62.dll"
                "$<TARGET_FILE_DIR:${engine_target}>/jpeg62.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${NIMBO_OGRE_RUNTIME_ROOT}/bin/debug/brotlicommon.dll"
                "$<TARGET_FILE_DIR:${engine_target}>/brotlicommon.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${NIMBO_OGRE_RUNTIME_ROOT}/bin/debug/brotlidec.dll"
                "$<TARGET_FILE_DIR:${engine_target}>/brotlidec.dll")
    endif()

    if(NIMBO_OGRE_RUNTIME_ROOT AND EXISTS "${NIMBO_OGRE_RUNTIME_ROOT}/bin/release/freetype.dll")
        add_custom_command(TARGET ${engine_target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${NIMBO_OGRE_RUNTIME_ROOT}/bin/release/freetype.dll"
                "$<TARGET_FILE_DIR:${engine_target}>/freetype.dll")
    endif()

    if(NIMBO_OGRE_RUNTIME_ROOT AND EXISTS "${NIMBO_OGRE_RUNTIME_ROOT}/bin/release/bz2.dll")
        add_custom_command(TARGET ${engine_target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${NIMBO_OGRE_RUNTIME_ROOT}/bin/release/bz2.dll"
                "$<TARGET_FILE_DIR:${engine_target}>/bz2.dll")
    endif()

    if(NIMBO_OGRE_RUNTIME_ROOT AND EXISTS "${NIMBO_OGRE_RUNTIME_ROOT}/bin/release/libpng16.dll")
        add_custom_command(TARGET ${engine_target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${NIMBO_OGRE_RUNTIME_ROOT}/bin/release/libpng16.dll"
                "$<TARGET_FILE_DIR:${engine_target}>/libpng16.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${NIMBO_OGRE_RUNTIME_ROOT}/bin/release/z.dll"
                "$<TARGET_FILE_DIR:${engine_target}>/z.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${NIMBO_OGRE_RUNTIME_ROOT}/bin/release/jpeg62.dll"
                "$<TARGET_FILE_DIR:${engine_target}>/jpeg62.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${NIMBO_OGRE_RUNTIME_ROOT}/bin/release/brotlicommon.dll"
                "$<TARGET_FILE_DIR:${engine_target}>/brotlicommon.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${NIMBO_OGRE_RUNTIME_ROOT}/bin/release/brotlidec.dll"
                "$<TARGET_FILE_DIR:${engine_target}>/brotlidec.dll")
    endif()
endfunction()

function(nimbo_copy_engine_runtime target_name)
    add_custom_command(TARGET ${target_name} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "$<TARGET_FILE_DIR:Nimbo::Engine>"
            "$<TARGET_FILE_DIR:${target_name}>"
        COMMENT "Copiando NimboEngine DLL/SO e dependências de runtime para $<TARGET_FILE_DIR:${target_name}>")
endfunction()

function(nimbo_setup_demo_runtime target_name assets_dir)
    nimbo_copy_engine_runtime(${target_name})

    add_custom_target(${target_name}_assets
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${assets_dir}"
            "$<TARGET_FILE_DIR:${target_name}>/assets"
        COMMENT "Copiando assets de ${assets_dir} para $<TARGET_FILE_DIR:${target_name}>/assets")
    add_dependencies(${target_name} ${target_name}_assets)
endfunction()
