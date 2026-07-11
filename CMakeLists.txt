cmake_minimum_required(VERSION 3.16)

project(HandySignalSlot
    VERSION 1.0.0
    DESCRIPTION "A lightweight C++ signal-slot library"
    LANGUAGES CXX
)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(CTest)

option(HANDYSIGNALSLOT_BUILD_SHARED "Build HandySignalSlot as a shared library" OFF)
option(HANDYSIGNALSLOT_BUILD_EXAMPLES "Build examples" ON)
option(HANDYSIGNALSLOT_BUILD_TESTS "Build regression tests" ON)

set(HANDYSIGNALSLOT_TARGET HandySignalSlot)
set(HANDYSIGNALSLOT_HEADERS
    include/Connection.h
    include/CommonTypes.h
        include/Signal.hpp
        include/SignalData.hpp
    include/SignalDataBase.h
        include/ThreadPool.hpp
    include/Trackable.h
)
set(HANDYSIGNALSLOT_SOURCES
    src/Connection.cpp
    src/Trackable.cpp
)

if(HANDYSIGNALSLOT_BUILD_SHARED)
    add_library(${HANDYSIGNALSLOT_TARGET} SHARED
        ${HANDYSIGNALSLOT_HEADERS}
        ${HANDYSIGNALSLOT_SOURCES}
    )
else()
    add_library(${HANDYSIGNALSLOT_TARGET} STATIC
        ${HANDYSIGNALSLOT_HEADERS}
        ${HANDYSIGNALSLOT_SOURCES}
    )
endif()

add_library(HandySignalSlot::HandySignalSlot ALIAS ${HANDYSIGNALSLOT_TARGET})

find_package(Threads REQUIRED)

target_link_libraries(${HANDYSIGNALSLOT_TARGET}
    PUBLIC Threads::Threads
)

target_compile_features(${HANDYSIGNALSLOT_TARGET}
    PUBLIC cxx_std_17
)

if(MSVC)
    target_compile_options(${HANDYSIGNALSLOT_TARGET} PRIVATE /utf-8)
endif()

target_include_directories(${HANDYSIGNALSLOT_TARGET}
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

set_target_properties(${HANDYSIGNALSLOT_TARGET} PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    OUTPUT_NAME HandySignalSlot
)

if(WIN32 AND HANDYSIGNALSLOT_BUILD_SHARED)
    set_target_properties(${HANDYSIGNALSLOT_TARGET} PROPERTIES
        WINDOWS_EXPORT_ALL_SYMBOLS ON
    )
endif()

if(HANDYSIGNALSLOT_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(BUILD_TESTING AND HANDYSIGNALSLOT_BUILD_TESTS)
    add_subdirectory(tests)
endif()

install(TARGETS ${HANDYSIGNALSLOT_TARGET}
    EXPORT HandySignalSlotTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(FILES ${HANDYSIGNALSLOT_HEADERS}
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/HandySignalSlotConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/HandySignalSlotConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/HandySignalSlotConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/HandySignalSlot"
)

install(EXPORT HandySignalSlotTargets
    FILE HandySignalSlotTargets.cmake
    NAMESPACE HandySignalSlot::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/HandySignalSlot"
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/HandySignalSlotConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/HandySignalSlotConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/HandySignalSlot"
)
