# src/CMakeLists.txt

# サブディレクトリ追加 
add_subdirectory(huz)
add_subdirectory(common)
add_subdirectory(platform/sdl2)
add_subdirectory(platform/net)
add_subdirectory(debug)
add_subdirectory(render/d3d12)
add_subdirectory(devices)
add_subdirectory(emu)

# 実行ファイル。できるファイルの名前は huz 
add_executable(c62emu
	main.cpp
)

set_target_properties(c62emu PROPERTIES
	OUTPUT_NAME huz
)

target_include_directories(c62emu PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(c62emu PRIVATE
	c62emu_huz
)


