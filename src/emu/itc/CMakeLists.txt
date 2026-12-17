# src/emu/itc

add_library(c62emu_itc STATIC
	itc_reg.h
	itc_core.h
	itc_core.cpp
)

target_include_directories(c62emu_itc PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_itc PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)
