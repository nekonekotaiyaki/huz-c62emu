# tools/padcheck/CMakeLists.txt

# ファイル追加 
add_executable(padcheck main.cpp)

# パスを通す（ハットの番号を、huz の入力と同じ定義から取る） 
target_include_directories(padcheck PRIVATE
	${CMAKE_SOURCE_DIR}/src
)

# リンク 
find_package(SDL2 REQUIRED)
target_link_libraries(padcheck PRIVATE
	SDL2::SDL2main
	SDL2::SDL2-static
)

