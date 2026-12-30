# src/devices/backup

add_library(c62emu_backup STATIC
	backup_file.h
	backup_file.cpp
)

target_include_directories(c62emu_backup PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_backup PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)

target_link_libraries(c62emu_backup PRIVATE
	c62emu_common
)
