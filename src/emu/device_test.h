//--------------------------------------------------------------------------------------------------
// File		: device_test.h
// Desc		: デバイスのテストコード（CPU なしで、画面と音を出して確かめるもの）を動かすかどうか
//
// 1 にすると、リセットと毎フレームの処理で、テスト用の絵、音、コマンドをデバイスに直接書く。ROM のプログラムも同じ
// デバイスに書くので、混ざって正しく動かない（HuC6273 は、コマンドが混ざって止まる）。プログラムを動かすときは 0 にすること
//
// コードは、デバイスごとの *_core_test.cpp と machine_test.cpp にある。リポジトリには入れていない。使うときは、
//   1. 次のファイルを置く
//        src/emu/c6230/c6230_core_test.cpp、src/emu/c6261/c6261_core_test.cpp、src/emu/c6270/c6270_core_test.cpp、
//        src/emu/c6272/c6272_core_test.cpp、src/emu/c6273/c6273_core_test.cpp、src/emu/machine_test.cpp
//   2. cmake に -DC62EMU_DEVICE_TEST=ON を付ける
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_DEVICE_TEST_H__
#define	__C62EMU_DEVICE_TEST_H__

#ifndef	C62EMU_DEVICE_TEST
#define	C62EMU_DEVICE_TEST		(0)
#endif

#endif	// __C62EMU_DEVICE_TEST_H__
