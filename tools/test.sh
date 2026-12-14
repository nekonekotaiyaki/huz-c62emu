#!/bin/bash
# tools/test.sh : テストだけをビルドして実行する（アプリ本体はビルドしない）
# 使い方: tools/test.sh [Debug|Release] [-v]
set -e
cd "$(dirname "$0")/.."
TYPE=Debug
VERBOSE=
for arg in "$@"; do
	case "$arg" in
	-v)	VERBOSE=--verbose ;;
	*)	TYPE=$arg ;;
	esac
done
mkdir -p build/test
cd build/test
cmake -G Ninja -DCMAKE_BUILD_TYPE=$TYPE -DC62EMU_BUILD_TESTS=ON ../..
cmake --build . --target c62emu_tests $VERBOSE
ctest --output-on-failure
