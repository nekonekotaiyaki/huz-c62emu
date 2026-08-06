# src/CMakeLists.txt

# 実行ファイル 
add_executable(c62emu
	main.cpp
)

target_include_directories(c62emu PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
)

