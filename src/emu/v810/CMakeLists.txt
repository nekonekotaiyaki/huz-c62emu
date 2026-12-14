# src/emu/v810

add_library(c62emu_v810 STATIC
	v810_reg.h
	v810_reg.cpp
	v810_inst.h
	v810_inst.cpp
	v810_bstr.cpp
	v810_fpp.cpp
	v810_core.h
	v810_core.cpp
)

target_include_directories(c62emu_v810 PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_v810 PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)
