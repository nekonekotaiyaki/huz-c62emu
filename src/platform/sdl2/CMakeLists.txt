# src/platform/sdl2

add_library(c62emu_platform_sdl2 STATIC
	sdl2_window.h
	sdl2_window.cpp
	sdl2_input.h
	sdl2_input.cpp
	sdl2_audio.h
	sdl2_audio.cpp
	sdl2_timer.h
	sdl2_timer.cpp
	sdl2_platform.h
	sdl2_platform.cpp
)

target_include_directories(c62emu_platform_sdl2 PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_platform_sdl2 PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)

find_package(SDL2 REQUIRED)
target_link_libraries(c62emu_platform_sdl2 PUBLIC
	SDL2::SDL2main
	SDL2::SDL2-static
)

