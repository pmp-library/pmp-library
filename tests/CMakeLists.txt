set(GOOGLE_TEST_ROOT
    external/googletest-1.18.0/googletest
    CACHE STRING "Google Test root")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(${PROJECT_SOURCE_DIR}/${GOOGLE_TEST_ROOT}
                    ${PROJECT_SOURCE_DIR}/${GOOGLE_TEST_ROOT}/include)

set(GOOGLE_TEST_SOURCES
    ${PROJECT_SOURCE_DIR}/${GOOGLE_TEST_ROOT}/src/gtest-all.cc
    ${PROJECT_SOURCE_DIR}/${GOOGLE_TEST_ROOT}/src/gtest_main.cc)

add_library(googletest STATIC ${GOOGLE_TEST_SOURCES})
target_compile_features(googletest PUBLIC cxx_std_14)

# silence warnings, see google/googletest#4762
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_CXX_COMPILER_VERSION
                                             VERSION_GREATER_EQUAL "21")
  target_compile_options(googletest INTERFACE "-Wno-character-conversion")
endif()

# set output path so that coverage testing works
set(EXECUTABLE_OUTPUT_PATH ${CMAKE_CURRENT_BINARY_DIR})

# copy test data
file(COPY ${PROJECT_SOURCE_DIR}/data DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

# source files
file(GLOB SOURCES ./*.cpp)

if(NOT PMP_BUILD_REGRESSIONS)
  list(FILTER SOURCES EXCLUDE REGEX ".*regression_test\\.cpp$")
endif()

# build test runner
add_executable(gtest_runner ${SOURCES})

if(UNIX OR APPLE)
  target_link_libraries(gtest_runner PRIVATE pmp googletest pthread
                                             pmp_sanitizer_flags)
elseif(WIN32)
  target_link_libraries(gtest_runner pmp googletest)
endif()

add_dependencies(gtest_runner googletest)

# copy dlls on windows
if(WIN32 AND BUILD_SHARED_LIBS)
  add_custom_command(
    TARGET gtest_runner
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:pmp>
            $<TARGET_FILE_DIR:gtest_runner>
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:googletest>
            $<TARGET_FILE_DIR:gtest_runner>)
endif()

# automatic test discovery has to go *after* dll copy above, otherwise
# gtest_runner does not work
include(GoogleTest)
gtest_discover_tests(gtest_runner)
