# src/platform/net

add_library(c62emu_platform_net STATIC
	tcp_server.h
	tcp_server.cpp
)

target_include_directories(c62emu_platform_net PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

if(WIN32)
	target_link_libraries(c62emu_platform_net PUBLIC
		ws2_32
	)
endif()
