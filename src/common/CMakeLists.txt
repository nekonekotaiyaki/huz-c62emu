# src/common

# 算術ライブラリ 
add_subdirectory(math)

add_library(c62emu_common STATIC
	logger.h
	logger.cpp
	config.h
	config.cpp
	file.h
	file.cpp
)

target_include_directories(c62emu_common PUBLIC
	${CMAKE_SOURCE_DIR}/src
)

target_compile_definitions(c62emu_common PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)

target_link_libraries(c62emu_common PUBLIC
	nlohmann_json
	c62emu_math
)

