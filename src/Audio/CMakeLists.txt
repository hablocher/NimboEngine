target_sources(NimboEngine PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Mp3Decoder.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/WindowsAudio.cpp")

target_include_directories(NimboEngine PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:include>")

if(WIN32)
    target_link_libraries(NimboEngine PRIVATE winmm)
endif()

add_library(NimboAudio INTERFACE)
target_link_libraries(NimboAudio INTERFACE NimboEngine)
add_library(Nimbo::Audio ALIAS NimboEngine)
