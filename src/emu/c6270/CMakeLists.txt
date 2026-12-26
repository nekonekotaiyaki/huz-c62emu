# src/emu/c6270

add_library(c62emu_c6270 STATIC
	c6270_reg.h
	c6270_core.h
	c6270_core.cpp
	c6270_bus.h
	c6270_bus.cpp
	c6270_ram.h
	c6270_ram.cpp
)

# テストコード（リポジトリには入れていない。emu/device_test.h の説明を参照）
if(C62EMU_DEVICE_TEST)
	target_sources(c62emu_c6270 PRIVATE c6270_core_test.cpp)
endif()

target_include_directories(c62emu_c6270 PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_c6270 PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)

