# src/emu/ioc

add_library(c62emu_ioc STATIC
	ioc_reg.h
	ioc_core.h
	ioc_core.cpp
)

target_include_directories(c62emu_ioc PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_ioc PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)
