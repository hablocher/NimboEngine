target_include_directories(NimboEngine PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>")

include(FetchContent)
FetchContent_Declare(nimbo_lua
    URL https://www.lua.org/ftp/lua-5.4.7.tar.gz
    URL_HASH SHA256=9FBF5E28EF86C69858F6D3D34ECCC32E911C1A28B4120FF3E84AAA70CFBF1E30)
FetchContent_GetProperties(nimbo_lua)
if(NOT nimbo_lua_POPULATED)
    FetchContent_Populate(nimbo_lua)
endif()
file(GLOB _nimbo_lua_sources "${nimbo_lua_SOURCE_DIR}/src/*.c")
list(REMOVE_ITEM _nimbo_lua_sources
    "${nimbo_lua_SOURCE_DIR}/src/lua.c" "${nimbo_lua_SOURCE_DIR}/src/luac.c" "${nimbo_lua_SOURCE_DIR}/src/onelua.c")
add_library(nimbo_lua STATIC ${_nimbo_lua_sources})
target_include_directories(nimbo_lua PUBLIC "${nimbo_lua_SOURCE_DIR}/src")
set_target_properties(nimbo_lua PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    set_property(TARGET nimbo_lua PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
    target_compile_options(nimbo_lua PRIVATE "$<$<CONFIG:Debug>:/MDd>" "$<$<NOT:$<CONFIG:Debug>>:/MD>")
endif()
target_compile_definitions(nimbo_lua PRIVATE LUA_USE_C89)
target_sources(NimboEngine PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/LuaRuntime.cpp")
target_link_libraries(NimboEngine PRIVATE nimbo_lua)

add_library(NimboScripting INTERFACE)
target_link_libraries(NimboScripting INTERFACE NimboEngine)
add_library(Nimbo::Scripting ALIAS NimboEngine)
