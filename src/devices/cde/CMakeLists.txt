# src/devices/cde

add_library(c62emu_cde STATIC
	cde_media.h
	cde_media.cpp
)

target_include_directories(c62emu_cde PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_cde PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)

target_link_libraries(c62emu_cde PRIVATE
	c62emu_common
)
