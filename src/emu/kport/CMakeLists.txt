# src/emu/kport

add_library(c62emu_kport STATIC
	kport_reg.h
	kport_core.h
	kport_core.cpp
)

target_include_directories(c62emu_kport PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_kport PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)
