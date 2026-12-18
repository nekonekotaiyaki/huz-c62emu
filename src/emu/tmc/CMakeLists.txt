# src/emu/tmc

add_library(c62emu_tmc STATIC
	tmc_reg.h
	tmc_core.h
	tmc_core.cpp
)

target_include_directories(c62emu_tmc PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_tmc PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)
