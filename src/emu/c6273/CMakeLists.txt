# src/emu/c6273

add_subdirectory(cmdop)

add_library(c62emu_c6273 STATIC
	c6273_reg.h
	c6273_iclockreceiver.h
	c6273_icmdbus.h
	c6273_icmdbusdevice.h
	c6273_icmddispatcher.h
	c6273_icmdop.h
	c6273_ipebusreceiver.h
	c6273_ipixeltiming.h
	c6273_core.h
	c6273_core.cpp
	c6273_cmdfifo.h
	c6273_cmdfifo.cpp
	c6273_cmdbus.h
	c6273_cmdbus.cpp
	c6273_cmdproc.h
	c6273_cmdproc.cpp
	c6273_cmdop.h
	c6273_pixelfifo.h
	c6273_pixelfifo.cpp
	c6273_TE.h
	c6273_TE.cpp
	c6273_TE_reg.h
	c6273_TE_reg.cpp
	c6273_TE_cop_core.h
	c6273_TE_cop_core.cpp
	c6273_TE_cop_mtx.h
	c6273_TE_cop_mtx.cpp
	c6273_TE_cop_light.h
	c6273_TE_cop_light.cpp
	c6273_TE_clip.h
	c6273_TE_clip.cpp
	c6273_PE_reg.h
	c6273_PE.h
	c6273_PE.cpp
	c6273_memctrl.h
	c6273_memctrl.cpp
	c6273_texbuff.h
	c6273_texbuff.cpp
	c6273_spctrl.h
	c6273_spctrl.cpp
)

# テストコード（リポジトリには入れていない。emu/device_test.h の説明を参照）
if(C62EMU_DEVICE_TEST)
	target_sources(c62emu_c6273 PRIVATE c6273_core_test.cpp)
endif()

target_include_directories(c62emu_c6273 PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_c6273 PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)

target_link_libraries(c62emu_c6273 PRIVATE
	c62emu_c6273_cmdop
)


