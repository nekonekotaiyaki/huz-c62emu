# test

add_executable(test_v810
	v810/test_v810.cpp
)

target_link_libraries(test_v810 PRIVATE
	c62emu_v810
)

add_test(NAME test_v810 COMMAND test_v810)

add_executable(test_bus
	bus/test_bus.cpp
)

target_link_libraries(test_bus PRIVATE
	c62emu_bus
	c62emu_v810
)

add_test(NAME test_bus COMMAND test_bus)

add_executable(test_itc
	itc/test_itc.cpp
)

target_link_libraries(test_itc PRIVATE
	c62emu_itc
	c62emu_bus
)

add_test(NAME test_itc COMMAND test_itc)

add_executable(test_tmc
	tmc/test_tmc.cpp
)

target_link_libraries(test_tmc PRIVATE
	c62emu_tmc
	c62emu_bus
)

add_test(NAME test_tmc COMMAND test_tmc)

add_executable(test_kport
	kport/test_kport.cpp
)

target_link_libraries(test_kport PRIVATE
	c62emu_kport
	c62emu_bus
)

add_test(NAME test_kport COMMAND test_kport)

add_executable(test_nmi_or
	nmi_or/test_nmi_or.cpp
	${CMAKE_SOURCE_DIR}/src/emu/nmi_or.cpp
)
target_include_directories(test_nmi_or PRIVATE
	${CMAKE_SOURCE_DIR}/src
)


add_test(NAME test_nmi_or COMMAND test_nmi_or)

add_executable(test_pio
	pio/test_pio.cpp
)

target_link_libraries(test_pio PRIVATE
	c62emu_pio
	c62emu_bus
)

add_test(NAME test_pio COMMAND test_pio)

add_executable(test_ioc
	ioc/test_ioc.cpp
)

target_link_libraries(test_ioc PRIVATE
	c62emu_ioc
	c62emu_bus
)

add_test(NAME test_ioc COMMAND test_ioc)

add_executable(test_c6270
	c6270/test_c6270.cpp
)

target_link_libraries(test_c6270 PRIVATE
	c62emu_c6270
)

add_test(NAME test_c6270 COMMAND test_c6270)

add_executable(test_c6272
	c6272/test_c6272.cpp
)

target_link_libraries(test_c6272 PRIVATE
	c62emu_c6272
)

add_test(NAME test_c6272 COMMAND test_c6272)

add_executable(test_c6273
	c6273/test_c6273.cpp
)

# c6273 のメモリコントローラが Logger を使う 
target_link_libraries(test_c6273 PRIVATE
	c62emu_c6273
	c62emu_common
)

add_test(NAME test_c6273 COMMAND test_c6273 test_c6271 test_cde test_scsi_cdrom)

add_executable(test_debug_server
	debug/test_debug_server.cpp
)

target_link_libraries(test_debug_server PRIVATE
	c62emu_debug
)

add_test(NAME test_debug_server COMMAND test_debug_server)

add_executable(test_control_server
	debug/test_control_server.cpp
)

target_link_libraries(test_control_server PRIVATE
	c62emu_debug
)

add_test(NAME test_control_server COMMAND test_control_server)

add_executable(test_c6271
	c6271/test_c6271.cpp
)

target_link_libraries(test_c6271 PRIVATE
	c62emu_c6271
)

add_test(NAME test_c6271 COMMAND test_c6271)

add_executable(test_cde
	cde/test_cde.cpp
)

target_link_libraries(test_cde PRIVATE
	c62emu_cde
)

add_test(NAME test_cde COMMAND test_cde)

add_executable(test_scsi_cdrom
	scsi/test_scsi_cdrom.cpp
)

target_link_libraries(test_scsi_cdrom PRIVATE
	c62emu_scsi
)

add_test(NAME test_scsi_cdrom COMMAND test_scsi_cdrom)

add_executable(test_c6230
	c6230/test_c6230.cpp
)

target_link_libraries(test_c6230 PRIVATE
	c62emu_c6230
)

add_test(NAME test_c6230 COMMAND test_c6230)

add_executable(test_backup
	backup/test_backup.cpp
)

target_link_libraries(test_backup PRIVATE
	c62emu_backup
	c62emu_debug
)

add_test(NAME test_backup COMMAND test_backup)

# tools/test.sh はこのターゲットだけをビルドする（テストを足したら DEPENDS に追加）
add_custom_target(c62emu_tests DEPENDS test_v810 test_bus test_itc test_nmi_or test_tmc test_kport test_pio test_debug_server test_control_server test_ioc test_c6270 test_c6272 test_c6273 test_c6230 test_c6271 test_cde test_scsi_cdrom test_backup)
