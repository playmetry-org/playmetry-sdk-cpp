cmake_minimum_required(VERSION 3.10)

project(Playmetry LANGUAGES CXX)

# Tests are built when the library is the project being built, and stay out of
# the way when an engine adds this directory to its own build.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(PLAYMETRY_STANDALONE ON)
else()
    set(PLAYMETRY_STANDALONE OFF)
endif()

option(PLAYMETRY_BUILD_TESTS "Build the tests of the client" ${PLAYMETRY_STANDALONE})
option(PLAYMETRY_BUILD_EXAMPLE "Build the example host on libcurl" OFF)
option(PLAYMETRY_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ${PLAYMETRY_STANDALONE})

set(PLAYMETRY_PUBLIC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/include)
set(PLAYMETRY_PRIVATE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)

set(PLAYMETRY_PUBLIC_HEADERS
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/AdRevenueDesc.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/Client.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/ClientDesc.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/HeaderDesc.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/ParameterDesc.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/Playmetry.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/ProductDesc.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/PurchaseDesc.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/RequestDesc.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/ResponseDesc.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/StatisticsDesc.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/Transport.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/Value.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/ValueType.h
)

set(PLAYMETRY_CONFIG_HEADERS
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/Config/Char.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/Config/Config.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/Config/Deque.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/Config/Lambda.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/Config/Mutex.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/Config/SharedPtr.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/Config/String.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/Config/StringView.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/Config/Timestamp.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/Config/Vector.h
    ${PLAYMETRY_PUBLIC_DIR}/Playmetry/Config/Version.h
)

set(PLAYMETRY_PRIVATE_HEADERS
    ${PLAYMETRY_PRIVATE_DIR}/ClientCore.h
    ${PLAYMETRY_PRIVATE_DIR}/ClockHelper.h
    ${PLAYMETRY_PRIVATE_DIR}/EClockType.h
    ${PLAYMETRY_PRIVATE_DIR}/EventDesc.h
    ${PLAYMETRY_PRIVATE_DIR}/HeldPurchaseDesc.h
    ${PLAYMETRY_PRIVATE_DIR}/HexHelper.h
    ${PLAYMETRY_PRIVATE_DIR}/JsonHelper.h
    ${PLAYMETRY_PRIVATE_DIR}/MomentDesc.h
    ${PLAYMETRY_PRIVATE_DIR}/PurchaseKeeper.h
    ${PLAYMETRY_PRIVATE_DIR}/Randomizer.h
)

set(PLAYMETRY_PRIVATE_SOURCES
    ${PLAYMETRY_PRIVATE_DIR}/Client.cpp
    ${PLAYMETRY_PRIVATE_DIR}/ClientCore.cpp
    ${PLAYMETRY_PRIVATE_DIR}/ClockHelper.cpp
    ${PLAYMETRY_PRIVATE_DIR}/HexHelper.cpp
    ${PLAYMETRY_PRIVATE_DIR}/JsonHelper.cpp
    ${PLAYMETRY_PRIVATE_DIR}/PurchaseKeeper.cpp
    ${PLAYMETRY_PRIVATE_DIR}/Randomizer.cpp
    ${PLAYMETRY_PRIVATE_DIR}/Value.cpp
)

source_group(Interface FILES ${PLAYMETRY_PUBLIC_HEADERS})
source_group(Config FILES ${PLAYMETRY_CONFIG_HEADERS})
source_group(Headers FILES ${PLAYMETRY_PRIVATE_HEADERS})
source_group(Sources FILES ${PLAYMETRY_PRIVATE_SOURCES})

add_library(${PROJECT_NAME} STATIC
    ${PLAYMETRY_PUBLIC_HEADERS}
    ${PLAYMETRY_CONFIG_HEADERS}
    ${PLAYMETRY_PRIVATE_HEADERS}
    ${PLAYMETRY_PRIVATE_SOURCES}
)

add_library(Playmetry::Playmetry ALIAS ${PROJECT_NAME})

target_include_directories(${PROJECT_NAME}
    PUBLIC ${PLAYMETRY_PUBLIC_DIR}
    PRIVATE ${PLAYMETRY_PRIVATE_DIR}
)

target_compile_features(${PROJECT_NAME} PUBLIC cxx_std_17)

set_target_properties(${PROJECT_NAME} PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)

find_package(Threads REQUIRED)

target_link_libraries(${PROJECT_NAME} PUBLIC Threads::Threads)

# The warnings are for the code of this directory only: PRIVATE keeps them
# away from the engine that links the library.
if(MSVC)
    set(PLAYMETRY_WARNINGS /W4)

    if(PLAYMETRY_WARNINGS_AS_ERRORS)
        list(APPEND PLAYMETRY_WARNINGS /WX)
    endif()
else()
    set(PLAYMETRY_WARNINGS -Wall -Wextra -Wpedantic -Wshadow -Wconversion)

    if(PLAYMETRY_WARNINGS_AS_ERRORS)
        list(APPEND PLAYMETRY_WARNINGS -Werror)
    endif()
endif()

target_compile_options(${PROJECT_NAME} PRIVATE ${PLAYMETRY_WARNINGS})

if(PLAYMETRY_BUILD_TESTS)
    enable_testing()

    set(PLAYMETRY_TESTS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/tests)

    add_executable(PlaymetryTests
        ${PLAYMETRY_TESTS_DIR}/main.cpp
        ${PLAYMETRY_TESTS_DIR}/TestCheck.cpp
        ${PLAYMETRY_TESTS_DIR}/TestCheck.h
        ${PLAYMETRY_TESTS_DIR}/TestHost.cpp
        ${PLAYMETRY_TESTS_DIR}/TestHost.h
    )

    # The tests also reach the helpers that are not part of the interface.
    target_include_directories(PlaymetryTests PRIVATE ${PLAYMETRY_PRIVATE_DIR})
    target_compile_options(PlaymetryTests PRIVATE ${PLAYMETRY_WARNINGS})

    # The tests have texts beyond ASCII, and MSVC takes a source for a file in
    # the code page of the system unless it is told otherwise.
    if(MSVC)
        target_compile_options(PlaymetryTests PRIVATE /utf-8)
    endif()

    target_link_libraries(PlaymetryTests PRIVATE ${PROJECT_NAME})

    add_test(NAME PlaymetryTests COMMAND PlaymetryTests)

    # The behaviour all the clients of Playmetry share, whatever the language.
    add_executable(PlaymetryScenarios
        ${PLAYMETRY_TESTS_DIR}/scenarios.cpp
        ${PLAYMETRY_TESTS_DIR}/ScenarioRunner.cpp
        ${PLAYMETRY_TESTS_DIR}/ScenarioRunner.h
        ${PLAYMETRY_TESTS_DIR}/TestHost.cpp
        ${PLAYMETRY_TESTS_DIR}/TestHost.h
    )

    target_compile_options(PlaymetryScenarios PRIVATE ${PLAYMETRY_WARNINGS})
    target_link_libraries(PlaymetryScenarios PRIVATE ${PROJECT_NAME})

    # The scenarios live in a repository of their own, next to this one unless
    # the variable names another place.
    set(PLAYMETRY_SCENARIOS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../playmetry-sdk-scenarios/scenarios CACHE PATH "The folder scenarios of the repository playmetry-sdk-scenarios")

    if(IS_DIRECTORY "${PLAYMETRY_SCENARIOS_DIR}")
        add_test(NAME PlaymetryScenarios COMMAND PlaymetryScenarios "${PLAYMETRY_SCENARIOS_DIR}")
    else()
        message(STATUS "Playmetry: there is no ${PLAYMETRY_SCENARIOS_DIR}, the test PlaymetryScenarios is not registered")
    endif()
endif()

if(PLAYMETRY_BUILD_EXAMPLE)
    find_package(CURL REQUIRED)

    set(PLAYMETRY_EXAMPLE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/example)

    add_executable(PlaymetryExample
        ${PLAYMETRY_EXAMPLE_DIR}/main.cpp
        ${PLAYMETRY_EXAMPLE_DIR}/CurlHelper.cpp
        ${PLAYMETRY_EXAMPLE_DIR}/CurlHelper.h
    )

    target_compile_options(PlaymetryExample PRIVATE ${PLAYMETRY_WARNINGS})
    target_link_libraries(PlaymetryExample PRIVATE ${PROJECT_NAME} CURL::libcurl)
endif()
