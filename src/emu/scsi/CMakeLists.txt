# src/emu/scsi

add_library(c62emu_scsi STATIC
	scsi_target.h
	scsi_target.cpp
	scsi_cdrom.h
	scsi_cdrom.cpp
)

target_include_directories(c62emu_scsi PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_scsi PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)
