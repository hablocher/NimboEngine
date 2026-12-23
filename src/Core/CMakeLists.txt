target_sources(NimboEngine PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/CrashDiagnostics.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/AssetManager.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Logger.cpp")

target_include_directories(NimboEngine PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>")

target_link_libraries(NimboEngine PRIVATE miniz)
if(WIN32)
    target_link_libraries(NimboEngine PRIVATE dbghelp)
endif()

add_library(NimboCore INTERFACE)
target_link_libraries(NimboCore INTERFACE NimboEngine)
add_library(Nimbo::Core ALIAS NimboEngine)
