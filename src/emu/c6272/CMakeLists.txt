# src/emu/c6272

add_library(c62emu_c6272 STATIC
	c6272_reg.h
	c6272_bg.h
	c6272_bg.cpp
	c6272_core.h
	c6272_core.cpp
	c6272_kbus.h
	c6272_kbus.cpp
	c6272_kr.h
	c6272_kr.cpp
	c6272_ks.h
	c6272_ks.cpp
	c6272_scsibus.h
	c6272_scsibus.cpp
	c6272_scsi.h
	c6272_scsi.cpp
)

# テストコード（リポジトリには入れていない。emu/device_test.h の説明を参照）
if(C62EMU_DEVICE_TEST)
	target_sources(c62emu_c6272 PRIVATE c6272_core_test.cpp)
endif()

target_include_directories(c62emu_c6272 PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_c6272 PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)


