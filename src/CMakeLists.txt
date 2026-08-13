# src/CMakeLists.txt

# サブディレクトリ追加 
add_subdirectory(common)
add_subdirectory(platform/sdl2)
add_subdirectory(render/d3d12)

# 実行ファイル 
add_executable(c62emu
	main.cpp
	huz_app.h
	huz_app.cpp
	emu/machine.h
	emu/machine.cpp
)


target_include_directories(c62emu PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(c62emu PRIVATE
	c62emu_common
	c62emu_platform_sdl2
	c62emu_render_d3d12
)


