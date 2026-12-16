# src/emu/bus

add_library(c62emu_bus STATIC
	bus_map.h
	bus_error.h
	bus_error.cpp
	bus_core.h
	bus_core.cpp
)

target_include_directories(c62emu_bus PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_bus PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)
