# c62emu

cmake_minimum_required(VERSION 3.16)
project(c62emu)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MINGW)
	# 静的リンクにするオプション例
	# -static-libgcc, -static-libstdc++はlibgccとlibstdc++の静的リンク
	set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -static-libgcc -static-libstdc++")
	set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -static")
endif()

# 最適化レベルの設定 
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -O0")
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3")

# 出力先 
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin)

# デバッグ定義 
add_compile_definitions($<$<CONFIG:Debug>:C62EMU_DEBUG>)

# デバイスのテストコードを動かすか（src/emu/device_test.h の説明を参照）
option(C62EMU_DEVICE_TEST "デバイスのテストコードを動かす" OFF)
if(C62EMU_DEVICE_TEST)
	add_compile_definitions(C62EMU_DEVICE_TEST=1)
endif()

# サードパーティライブラリの追加 
add_library(nlohmann_json INTERFACE)

# サードパーティライブラリのインクルードを通す 
target_include_directories(nlohmann_json INTERFACE
	${CMAKE_SOURCE_DIR}/third_party
)

# ツール類のコンパイル  
add_subdirectory(tools)

# srcディレクトリに移動 
add_subdirectory(src)

# テスト（cmake -DC62EMU_BUILD_TESTS=ON）
option(C62EMU_BUILD_TESTS "Build unit tests" OFF)
if(C62EMU_BUILD_TESTS)
	enable_testing()
	add_subdirectory(test)
endif()

