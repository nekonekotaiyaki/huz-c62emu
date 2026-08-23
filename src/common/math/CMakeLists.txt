# src/common/math/CMakeLists.txt

# ファイル追加 
add_library(c62emu_math STATIC
	mathtypes.h
	vec3.h
	vec3.cpp
	quat.h
	quat.cpp
	mtx44.h
	mtx44.cpp
)

# デバッグシンボル 
target_compile_definitions(c62emu_math PRIVATE
    $<$<CONFIG:Debug>:C62EMU_DEBUG>
)

# directxmath
target_include_directories(c62emu_math PUBLIC
	$ENV{MINGW_PREFIX}/include
	${CMAKE_CURRENT_SOURCE_DIR}
)

