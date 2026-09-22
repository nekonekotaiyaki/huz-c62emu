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
	c6272/c6272_reg.h
	c6272/c6272_core.h
	c6272/c6272_core.cpp
	c6272/c6272_kbus.h
	c6272/c6272_kbus.cpp
	c6272/c6272_kr.h
	c6272/c6272_kr.cpp
	c6272/c6272_ks.h
	c6272/c6272_ks.cpp
	c6230/c6230_core.h
	c6230/c6230_core.cpp
	c6230/c6230_psg.h
	c6230/c6230_psg.cpp
	c6230/c6230_adp.h
	c6230/c6230_adp.cpp
	c6230/c6230_adp_chan.h
	c6230/c6230_adp_chan.cpp
	c6230/c6230_linein.h
	c6230/c6230_linein.cpp
)

target_include_directories(c62emu_emu PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_emu PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)

target_link_libraries(c62emu_emu PRIVATE c62emu_device)

