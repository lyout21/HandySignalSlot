add_executable(HandySignalSlotExamples
    main.cpp
    basic_usage.cpp
    connection_types.cpp
    lifecycle_example.cpp
    test_advanced.cpp
)

target_link_libraries(HandySignalSlotExamples
    PRIVATE HandySignalSlot::HandySignalSlot
)

target_compile_features(HandySignalSlotExamples
    PRIVATE cxx_std_17
)

if(MSVC)
    target_compile_options(HandySignalSlotExamples PRIVATE /utf-8)
endif()
