# src/emu

# デバイス毎にビルド 
add_subdirectory(c6261)
add_subdirectory(c6270)
add_subdirectory(c6271)
add_subdirectory(c6272)
add_subdirectory(c6273)
add_subdirectory(c6230)
add_subdirectory(itc)
add_subdirectory(tmc)
add_subdirectory(kport)
add_subdirectory(pio)
add_subdirectory(ioc)
add_subdirectory(v810)
add_subdirectory(bus)
add_subdirectory(scsi)

# ソース 
add_library(c62emu_emu STATIC
	machine.h
	machine.cpp
	nmi_or.h
	nmi_or.cpp
)

# テストコード（リポジトリには入れていない。emu/device_test.h の説明を参照）
if(C62EMU_DEVICE_TEST)
	target_sources(c62emu_emu PRIVATE machine_test.cpp)
endif()

target_include_directories(c62emu_emu PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_emu PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)

target_link_libraries(c62emu_emu PRIVATE
	c62emu_c6261
	c62emu_c6270
	c62emu_c6271
	c62emu_c6272
	c62emu_c6273
	c62emu_c6230
	c62emu_itc
	c62emu_tmc
	c62emu_kport
	c62emu_pio
	c62emu_ioc
	c62emu_v810
	c62emu_bus
	c62emu_scsi
	c62emu_device)

