#!/bin/sh
# Builds and runs the host tests of the protocol core.
set -e
cd "$(dirname "$0")"
g++ -std=c++17 -Wall -Wextra -o /tmp/test_desk_core test_desk_core.cpp ../../esphome/components/alza_et1/desk_core.cpp
/tmp/test_desk_core
