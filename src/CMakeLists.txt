# src/CMakeLists.txt

# 実行ファイル 
add_executable(c62emu
	main.cpp
	platform/sdl2/sdl2_window.cpp
	common/logger.cpp
)

target_include_directories(c62emu PRIVATE
	$ENV(MINGW_PREFIX)/include
	${CMAKE_CURRENT_SOURCE_DIR}
)

find_package(SDL2 REQUIRED)
target_link_libraries(c62emu PRIVATE
	SDL2::SDL2main
	SDL2::SDL2-static
)


