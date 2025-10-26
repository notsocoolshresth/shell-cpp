#!/bin/sh
set -e
vcpkg install > /dev/null 2>&1 || true
cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE=${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake > /dev/null 2>&1
cmake --build ./build > /dev/null 2>&1
exec ./build/shell "$@"
