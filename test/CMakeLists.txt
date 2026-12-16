# test

add_executable(test_v810
	v810/test_v810.cpp
)

target_link_libraries(test_v810 PRIVATE
	c62emu_v810
)

add_test(NAME test_v810 COMMAND test_v810)

add_executable(test_bus
	bus/test_bus.cpp
)

target_link_libraries(test_bus PRIVATE
	c62emu_bus
	c62emu_v810
)

add_test(NAME test_bus COMMAND test_bus)

# tools/test.sh はこのターゲットだけをビルドする（テストを足したら DEPENDS に追加）
add_custom_target(c62emu_tests DEPENDS test_v810 test_bus)
