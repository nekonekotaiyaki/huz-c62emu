//--------------------------------------------------------------------------------------------------
// File		: bus_map.h
// Desc		: PC-FXGA ボードのメモリマップ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_BUS_MAP_H__
#define	__C62EMU_BUS_MAP_H__

// ---- メモリ空間 ----
// 主メモリ（DRAM）。ゲートアレイは 0000_0000〜00FF_FFFF（最大16Mバイト）を扱える。ボードの実装は2Mバイト。
// CAUTION: FXGABOAD.WRI の図は 0000_0000〜3FFF_FFFF を「メモリ」としているが、FXGA_GA.WRI の記述
//          （00000000H〜00FFFFFFH）に合わせた。それより上の扱いは資料にないので Reserved にしている
#define	BUS_RAM_BASE			(0x00000000u)
#define	BUS_RAM_MAX				(0x01000000u)
#define	BUS_RAM_DEFAULT			(0x00200000u)

// メモリモード（configの値）。0=2MB（既定）、1=4MB、2=8MB、3=16MB
#define	BUS_MEMMODE_COUNT		(4)

// I/O空間のイメージ。メモリ空間のアドレス = BUS_IOIMAGE_BASE + I/O空間のアドレス
// （例：I/O 0000_0E00 は、メモリ 8000_0E00）。END は含まない
// CAUTION: 資料にイメージの終わりの記述がない。窓（A000_0000〜）の手前までとしている
#define	BUS_IOIMAGE_BASE		(0x80000000u)
#define	BUS_IOIMAGE_END			(0xA0000000u)

// ビットストリング命令用の窓。リードが A、ライトが B。64Mバイトずつ、デバイス4つ
// 窓の中のデバイスは、アドレスの bit27-26 で決まる（0=HuC6261、1=HuC6270#0、2=HuC6270#1、3=HuC6272）
#define	BUS_WIN_READ_BASE		(0xA0000000u)
#define	BUS_WIN_WRITE_BASE		(0xB0000000u)
#define	BUS_WIN_END				(0xC0000000u)
#define	BUS_WIN_SIZE			(0x04000000u)
#define	BUS_WIN_COUNT			(4)
#define	BUS_WIN_DEV_SHIFT		(26)

// デバッガ・パラレルポート（PIO。基板のマニュアルでは DBPIO）。メモリ空間だけにあって、I/O空間には無い。8ビット幅。
// F800_0000（A2=A1=0）、F800_0002（A2=0、A1=1）、F800_0004（A2=1、A1=0）の3つ。F800_0006 は資料にない
// CAUTION: 領域の大きさは資料にない。8バイトとしている（A2、A1 で選ぶ範囲）
#define	BUS_PIO_BASE			(0xF8000000u)
#define	BUS_PIO_SIZE			(0x00000008u)

// ROM（IPL）。FF00_0000〜FFFF_FFFF に、1Mバイトごとのイメージが見える。16ビット幅
// 実際の配置表（FXGABOAD.WRI の2.4）による。メモリマップの図は F000_0000 と読めるが、それは採らない
#define	BUS_ROM_BASE			(0xFF000000u)
#define	BUS_ROM_IMAGE_SIZE		(0x00100000u)

// ---- I/O空間 ----
// 0000_0000〜3FFF_FFFF。デバイスの割り当ては bus_core.cpp の表 (sIoMap)
#define	BUS_IO_SPACE_END		(0x40000000u)

// I/O空間のイメージ。I/O空間（IN、OUT 命令）の 8000_0000〜BFFF_FFFF にも、同じものが見える（FXGABOAD.WRI 2.1 の図の
// 「I/O（イメージ）」）。SDK のライブラリは、HuC6273 を IN、OUT 命令の 8050_0000 で使う
#define	BUS_IO_SPACE_IMAGE_BASE	(0x80000000u)
#define	BUS_IO_SPACE_IMAGE_END	(0xC0000000u)

// デバイスのバス幅（ビット）
#define	BUS_WIDTH_8				(8)
#define	BUS_WIDTH_16			(16)

// ---- アクセス時間 ----
// ウェイトのクロック数（0ウェイトの DRAM アクセス＝2クロックを基準にした余分）。
// DRAM は高速ページモードだけを使うものとして0（ページミスの 3 ウェイトはモデル化していない）
#define	BUS_WAIT_DRAM			(0)
#define	BUS_WAIT_ROM			(2)		// 4クロック。16ビット幅なので、32ビットは2回
// I/O は固定。通常の書き込みは6サイクル（ライトバッファが空なら0ウェイトの2サイクルだが、バッファは
// モデル化しない）。読み出しも同じにした（CAUTION）。拡張バスは4クロック
#define	BUS_WAIT_IO				(4)
#define	BUS_WAIT_EXT			(2)
// PIO の待ちは資料にない（CAUTION）。I/O と同じにした
#define	BUS_WAIT_PIO			(4)

#endif	// __C62EMU_BUS_MAP_H__
