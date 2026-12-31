# src/emu/c6261

add_library(c62emu_c6261 STATIC
	c6261_reg.h
	c6261_core.h
	c6261_core.cpp
	c6261_vdcbus.h
	c6261_vdcbus.cpp
	c6261_supbus.h
	c6261_supbus.cpp
	c6261_aurbus.h
	c6261_aurbus.cpp
	c6261_vdcbussel.h
	c6261_vdcbussel.cpp
)

target_include_directories(c62emu_c6261 PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_c6261 PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)

