# src/emu/pio

add_library(c62emu_pio STATIC
	pio_reg.h
	pio_core.h
	pio_core.cpp
	pio_stream.h
	pio_stream.cpp
)

target_include_directories(c62emu_pio PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_pio PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)
