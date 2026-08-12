# src/render/d3d12 D3D12バックエンド

add_library(c62emu_render_d3d12 STATIC
	d3d12_graphics.h
	d3d12_graphics.cpp
	gfxctx.h
	gfxctx.cpp
	cmdctx.h
	cmdctx.cpp
	transfer.h
	transfer.cpp
	descriptorheap.h
	descriptorheap.cpp
	fence.h
	fence.cpp
	gpubuffer.h
	gpubuffer.cpp
	swapchain.h
	swapchain.cpp
)

target_include_directories(c62emu_render_d3d12 PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_render_d3d12 PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)

target_link_libraries(c62emu_render_d3d12 PUBLIC
	d3d12
	dxgi
)
