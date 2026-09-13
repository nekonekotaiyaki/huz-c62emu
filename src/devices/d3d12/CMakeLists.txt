# src/device/d3d12/CMakeLists.txt

# シェーダー 
add_subdirectory(shader)


# 最終出力をライブラリに追加
add_library(c62emu_device STATIC
	nt_vce.h
	nt_vce.cpp
)

# パスを通す 
target_include_directories(c62emu_device PRIVATE
	${CMAKE_SOURCE_DIR}/src
	${CMAKE_CURRENT_SOURCE_DIR}
)

# デバッグシンボル 
target_compile_definitions(c62emu_device PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)

# シェーダーをリンク 
target_link_libraries(c62emu_device PRIVATE
	c62emu_devices_shader
	c62emu_render_d3d12
)

