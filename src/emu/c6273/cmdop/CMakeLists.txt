# src/emu/c6273/cmdop

add_library(c62emu_c6273_cmdop STATIC
	c6273_cmdop_0.h
	c6273_cmdop_1.h
	c6273_cmdop_1.cpp
	c6273_cmdop_2.h
	c6273_cmdop_2.cpp
	c6273_cmdop_3.h
	c6273_cmdop_3.cpp
	c6273_cmdop_4.h
	c6273_cmdop_4.cpp
	c6273_cmdop_6.h
	c6273_cmdop_6.cpp
	c6273_cmdop_7.h
	c6273_cmdop_7.cpp
	c6273_cmdop_8.h
	c6273_cmdop_8.cpp
	c6273_cmdop_9.h
	c6273_cmdop_9.cpp
	c6273_cmdop_a.h
	c6273_cmdop_a.cpp
	c6273_cmdop_c.h
	c6273_cmdop_c.cpp
	c6273_cmdop_d.h
	c6273_cmdop_d.cpp
	c6273_cmdop_e.h
	c6273_cmdop_e.cpp
	c6273_cmdop_f.h
	c6273_cmdop_f.cpp
)

target_include_directories(c62emu_c6273_cmdop PUBLIC
	${CMAKE_SOURCE_DIR}/src
	${CMAKE_SOURCE_DIR}/src/emu/c6273
)

target_compile_definitions(c62emu_c6273_cmdop PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)


