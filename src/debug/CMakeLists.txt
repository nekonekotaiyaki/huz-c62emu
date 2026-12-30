# src/debug

add_library(c62emu_debug STATIC
	control_server.h
	control_server.cpp
	debug_protocol.h
	debug_server.h
	debug_server.cpp
	pio_host.h
	pio_host.cpp
)

target_include_directories(c62emu_debug PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(c62emu_debug PUBLIC
	c62emu_platform_net
	c62emu_pio
)
