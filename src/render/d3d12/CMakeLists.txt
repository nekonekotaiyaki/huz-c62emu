# src/render/d3d12 D3D12バックエンド

# シェーダー 
add_subdirectory(shader)

add_library(c62emu_render_d3d12 STATIC
	d3d12_graphics.h
	d3d12_graphics.cpp
	swapchain.h
	swapchain.cpp
	cmdctx.h
	cmdctx.cpp
	fence.h
	fence.cpp
	rootsignature.h
	rootsignature.cpp
	pipelinestate.h
	pipelinestate.cpp
	descriptorheap.h
	descriptorheap.cpp
	gpubuffer.h
	gpubuffer.cpp
	vertexbuffer.h
	vertexbuffer.cpp
	indexbuffer.h
	indexbuffer.cpp
	constantbuffer.h
	constantbuffer.cpp
	computebuffer.h
	computebuffer.cpp
	transfer.h
	transfer.cpp
	processmeter.h
	processmeter.cpp
	gfxctx.h
	gfxctx.cpp
	videoout.h
	videoout.cpp
	texture2d.h
	texture2d.cpp
	compute.h
	compute.cpp
	compute_videoout.h
	compute_videoout.cpp
	videoout_source.h
	videoout_sandstorm.h
	videoout_sandstorm.cpp
)

target_include_directories(c62emu_render_d3d12 PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_render_d3d12 PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)

target_link_libraries(c62emu_render_d3d12 PRIVATE
	c62emu_common
	c62emu_d3d12_shader
)
target_link_libraries(c62emu_render_d3d12 PUBLIC
	d3d12
	dxgi
)
