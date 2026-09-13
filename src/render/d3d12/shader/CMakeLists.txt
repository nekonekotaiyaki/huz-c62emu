# src/render/d3d12/shader/CMakeLists.txt

# 生成情報 
set(GENERATED_BASE d3d12_shader_generated)
set(GENERATED_DIR ${CMAKE_CURRENT_SOURCE_DIR})
set(GENERATED_H ${GENERATED_DIR}/${GENERATED_BASE}.h)
set(GENERATED_CPP ${GENERATED_DIR}/${GENERATED_BASE}.cpp)

# 全てのシェーダーファイルを再帰的に収集
file(GLOB_RECURSE VERTEX_SHADERS ${CMAKE_CURRENT_SOURCE_DIR} "*.vsh")
file(GLOB_RECURSE PIXEL_SHADERS ${CMAKE_CURRENT_SOURCE_DIR} "*.psh")
file(GLOB_RECURSE COMPUTE_SHADERS ${CMAKE_CURRENT_SOURCE_DIR} "*.csh")
set(ALL_SHADERS ${VERTEX_SHADERS} ${PIXEL_SHADERS} ${COMPUTE_SHADERS})

# ソートしておく 
list(SORT ALL_SHADERS)

# sc実行 
string(REPLACE "_generated" "" SC_OUTPUT_BASE ${GENERATED_BASE})
add_custom_command(OUTPUT ${GENERATED_H} ${GENERATED_CPP}
	COMMAND $<TARGET_FILE:sc> ${SC_OUTPUT_BASE} ${ALL_SHADERS}
	COMMAND ${CMAKE_COMMAND} -E copy ${GENERATED_BASE}.h ${GENERATED_H}
	COMMAND ${CMAKE_COMMAND} -E copy ${GENERATED_BASE}.cpp ${GENERATED_CPP}
	COMMAND ${CMAKE_COMMAND} -E remove ${GENERATED_BASE}.h ${GENERATED_BASE}.cpp
	DEPENDS sc ${ALL_SHADERS}
	WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bin
)


# 最終出力をライブラリに追加
add_library(c62emu_d3d12_shader STATIC ${GENERATED_CPP})

# パスを通す 
target_include_directories(c62emu_d3d12_shader PRIVATE
	${CMAKE_SOURCE_DIR}/src
	${CMAKE_CURRENT_SOURCE_DIR}
)

# scを依存させる 
add_dependencies(c62emu_d3d12_shader sc)

# デバッグシンボル 
target_compile_definitions(c62emu_d3d12_shader PRIVATE
	$<$<CONFIG:Debug>:C62EMU_DEBUG>
)


