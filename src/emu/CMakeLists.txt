# src/emu

# ソース 
add_library(c62emu_emu STATIC
	machine.h
	machine.cpp
	c6261/c6261_reg.h
	c6261/c6261_core.h
	c6261/c6261_core.cpp
	c6261/c6261_vdcsel.h
	c6261/c6261_vdcsel.cpp
)

target_include_directories(c62emu_emu PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_emu PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)

target_link_libraries(c62emu_emu PRIVATE c62emu_device)

