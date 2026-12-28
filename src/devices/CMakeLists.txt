# src/device/CMakeLists.txt

add_subdirectory(d3d12/shader)
add_subdirectory(cde)

# 最終出力をライブラリに追加
add_library(c62emu_device STATIC
	d3d12/videotransfer.h
	d3d12/videotransfer.cpp
	d3d12/nt_vce.h
	d3d12/nt_vce.cpp
	d3d12/nt_vdcsel.h
	d3d12/nt_vdcsel.cpp
	d3d12/sup_rasterizer.h
	d3d12/sup_rasterizer.cpp
	d3d12/king_rasterizer.h
	d3d12/king_rasterizer.cpp
	d3d12/rain_rasterizer.h
	d3d12/rain_rasterizer.cpp
	d3d12/aur_rasterizer.h
	d3d12/aur_rasterizer.cpp
	d3d12/aur_frameprocess.h
	d3d12/aur_frameprocess.cpp
	sdl2/sb_mixer.h
	sdl2/sb_mixer.cpp
	sdl2/sb_input.h
	sdl2/sb_input.cpp
	sdl2/sb_resampled_input.h
	sdl2/sb_resampled_input.cpp
	sdl2/sb_direct_input.h
	sdl2/sb_direct_input.cpp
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
	samplerate
)

