# src/CMakeLists.txt

# サブディレクトリ追加 
add_subdirectory(render/d3d12)

# 実行ファイル 
add_executable(c62emu
	main.cpp
	common/logger.h
	common/logger.cpp
	platform/sdl2/sdl2_window.h
	platform/sdl2/sdl2_window.cpp
	platform/sdl2/sdl2_input.h
	platform/sdl2/sdl2_input.cpp
	platform/sdl2/sdl2_audio.h
	platform/sdl2/sdl2_audio.cpp
	platform/sdl2/sdl2_platform.h
	platform/sdl2/sdl2_platform.cpp
)


target_include_directories(c62emu PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
)

find_package(SDL2 REQUIRED)
target_link_libraries(c62emu PRIVATE
	SDL2::SDL2main
	SDL2::SDL2-static
	c62emu_render_d3d12
)


