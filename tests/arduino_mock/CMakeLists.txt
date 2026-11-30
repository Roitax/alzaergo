cmake_minimum_required(VERSION 3.5)
project(arduino_mock_builder C CXX)
include(ExternalProject)

ExternalProject_Add(arduino_mock
    GIT_REPOSITORY https://github.com/mmrazik/arduino-mock.git
    GIT_TAG hardware-serial
    PREFIX ${CMAKE_CURRENT_BINARY_DIR}/arduino_mock
    # The pinned googletest is old: allow its CMake minimum version and silence
    # the warnings of newer compilers, which it would treat as errors. It also
    # relies on <cstdint> being included implicitly.
    CMAKE_ARGS -DCMAKE_POLICY_VERSION_MINIMUM=3.5 "-DCMAKE_CXX_FLAGS=-w -include cstdint"
    INSTALL_COMMAND ""
)

ExternalProject_Get_Property(arduino_mock source_dir)
set(ARDUINO_MOCK_INCLUDE_DIRS ${source_dir}/include PARENT_SCOPE)

ExternalProject_Get_Property(arduino_mock binary_dir)
set(ARDUINO_MOCK_LIBS_DIR ${binary_dir} PARENT_SCOPE)