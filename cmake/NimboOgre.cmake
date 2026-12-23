set(NIMBO_OGRE_ROOT "" CACHE PATH
    "Root of an Ogre build or SDK installation (for example G:/CMake-Builds/Ogre)")

if(NIMBO_OGRE_ROOT)
    if(EXISTS "${NIMBO_OGRE_ROOT}/sdk/CMake/OGREConfig.cmake")
        list(PREPEND CMAKE_PREFIX_PATH "${NIMBO_OGRE_ROOT}/sdk")
        set(NIMBO_OGRE_RUNTIME_ROOT "${NIMBO_OGRE_ROOT}")
    else()
        list(PREPEND CMAKE_PREFIX_PATH "${NIMBO_OGRE_ROOT}")
        if(EXISTS "${NIMBO_OGRE_ROOT}/../bin")
            get_filename_component(
                NIMBO_OGRE_RUNTIME_ROOT
                "${NIMBO_OGRE_ROOT}/.."
                ABSOLUTE)
        else()
            set(NIMBO_OGRE_RUNTIME_ROOT "${NIMBO_OGRE_ROOT}")
        endif()
    endif()
endif()

find_package(OGRE CONFIG REQUIRED)

if(NOT TARGET OgreMain OR NOT TARGET OgreBites)
    message(FATAL_ERROR
        "The selected Ogre package must export the OgreMain and OgreBites targets.")
endif()

if(WIN32)
    set(NIMBO_OGRE_RENDER_SYSTEM_TARGET RenderSystem_Direct3D11)
else()
    set(NIMBO_OGRE_RENDER_SYSTEM_TARGET RenderSystem_GL3Plus)
endif()

if(NOT TARGET ${NIMBO_OGRE_RENDER_SYSTEM_TARGET})
    message(FATAL_ERROR
        "The selected Ogre package does not export the required render system target "
        "'${NIMBO_OGRE_RENDER_SYSTEM_TARGET}'.")
endif()
