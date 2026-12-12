# src/emu/c6271

add_library(c62emu_c6271 STATIC
	c6271_reg.h
	c6271_core.h
	c6271_core.cpp
	huffman/huffdec_tbl.cpp
)

target_include_directories(c62emu_c6271 PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_c6271 PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)

