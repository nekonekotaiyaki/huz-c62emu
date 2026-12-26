# src/emu/c6230

add_library(c62emu_c6230 STATIC
	c6230_reg.h
	c6230_core.h
	c6230_core.cpp
	c6230_isource.h
	c6230_psg.h
	c6230_psg.cpp
	c6230_psg_chan.h
	c6230_psg_chan.cpp
	c6230_psg_noise.h
	c6230_psg_noise.cpp
	c6230_psg_lfo.h
	c6230_psg_lfo.cpp
	c6230_adp.h
	c6230_adp.cpp
	c6230_adp_chan.h
	c6230_adp_chan.cpp
	c6230_linein.h
	c6230_linein.cpp
)

# テストコード（リポジトリには入れていない。emu/device_test.h の説明を参照）
if(C62EMU_DEVICE_TEST)
	target_sources(c62emu_c6230 PRIVATE c6230_core_test.cpp)
endif()

target_include_directories(c62emu_c6230 PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_c6230 PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)

