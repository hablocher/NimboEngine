add_executable(nimbo_map_tool
    main.cpp)

target_link_libraries(nimbo_map_tool
    PRIVATE
        Nimbo::Engine)

target_compile_features(nimbo_map_tool PRIVATE cxx_std_20)

nimbo_copy_engine_runtime(nimbo_map_tool)
