add_executable(HandySignalSlotRegressionTests
    regression_tests.cpp
)

target_link_libraries(HandySignalSlotRegressionTests
    PRIVATE HandySignalSlot::HandySignalSlot
)

target_compile_features(HandySignalSlotRegressionTests
    PRIVATE cxx_std_17
)

add_test(
    NAME HandySignalSlotRegressionTests
    COMMAND HandySignalSlotRegressionTests
)
