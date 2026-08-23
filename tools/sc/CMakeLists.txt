# tools/sc/CMakeLists.txt

# ファイル追加 
add_executable(sc main.cpp)

# パスを通す 
target_include_directories(sc PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
)

# リンク 
target_link_libraries(sc PRIVATE d3dcompiler_47)

