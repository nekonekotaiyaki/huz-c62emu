# src/huz/CMakeLists.txt

# 実行ファイル 
add_library(c62emu_huz STATIC
	huz_app.h
	huz_app.cpp
)

target_include_directories(c62emu_huz PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_huz PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)

target_link_libraries(c62emu_huz PRIVATE
	c62emu_common
	c62emu_platform_sdl2
	c62emu_render_d3d12
	c62emu_device
	c62emu_cde
	c62emu_backup
	c62emu_emu
	c62emu_debug
)


