//--------------------------------------------------------------------------------------------------
// File		: bus_core.cpp
// Desc		: PC-FXGA ボードのシステムバス
//--------------------------------------------------------------------------------------------------
#include "bus_core.h"
#include <string.h>

namespace c62emu {
namespace bus {

// I/O空間の割り当て（FXGABOAD.WRI 2.2）。各エントリは、次のエントリの手前まで続く。
// device が BUSDEV_NONE の範囲は Reserved
struct IOENTRY {
	u32			base;
	BusDevice	device;
};

static const IOENTRY sIoMap[] = {
	{ 0x00000000u, BUSDEV_KPORT },
	{ 0x00000100u, BUSDEV_C6230 },
	{ 0x00000200u, BUSDEV_C6271 },
	{ 0x00000300u, BUSDEV_C6261 },
	{ 0x00000400u, BUSDEV_C6270A },
	{ 0x00000500u, BUSDEV_C6270B },
	{ 0x00000600u, BUSDEV_C6272 },
	{ 0x00000700u, BUSDEV_EXT_RESET },		// 0700〜071F（0700 のみ）
	{ 0x00000720u, BUSDEV_SCU },			// 0720〜072F（SYSBOARD.H。FXGA 資料にない）
	{ 0x00000730u, BUSDEV_PTC },			// 0730〜073F（SYSBOARD.H。FXGA 資料にない）
	{ 0x00000740u, BUSDEV_NONE },			// 0740〜0BFF
	{ 0x00000C00u, BUSDEV_SYSTEM_CTRL },	// 0C00〜0DFF
	{ 0x00000E00u, BUSDEV_INTERRUPT },
	{ 0x00000F00u, BUSDEV_TIMER },
	{ 0x00001000u, BUSDEV_NONE },			// 1000〜3F_FFFF
	{ 0x00400000u, BUSDEV_EXT_IO },			// 40_0000〜40_00FF
	{ 0x00400100u, BUSDEV_NONE },			// 拡張I/O（Reserved）
	{ 0x00500000u, BUSDEV_C6273 },			// 50_0000〜50_FFFF（レジスタ）
	{ 0x00510000u, BUSDEV_C6273_TBP },		// 51_0000〜51_FFFF（テクスチャバッファ、パックモード、64Kバイト）
	{ 0x00520000u, BUSDEV_C6273_TBU },		// 52_0000〜53_FFFF（テクスチャバッファ、アンパックモード、128Kバイト）
	{ 0x00540000u, BUSDEV_NONE },			// 54_0000〜3FFF_FFFF（拡張I/O の Reserved を含む）
};
#define	IO_MAP_COUNT	((u32)(sizeof(sIoMap) / sizeof(sIoMap[0])))

// ビットストリング用の窓の中のデバイス（bit27-26 の値で引く）
static const BusDevice sWinDevice[BUS_WIN_COUNT] = {
	BUSDEV_C6261, BUSDEV_C6270A, BUSDEV_C6270B, BUSDEV_C6272
};

// レジスタ表の1行。offset は、デバイスの区画の先頭からのバイト数。
// rdNo、wrNo は、読むとき、書くときにデバイスへ渡すレジスタ番号（デバイスが決めた番号）。
// REG_NONE は、その向きのレジスタがないこと（バスエラーにはしない。読み出しは0、書き込みは捨てる）
#define	REG_NONE		(-1)
struct REGENTRY {
	u32	offset;
	s32	rdNo;
	s32	wrNo;
};

// K-PORT（FXGABOAD.WRI 2.4）。番号は #0 の CR/SR=0、DL=1、DH=2、#1 は 3、4、5。
// 幅は16ビット（VLIB.A の get_pad で、CR/SR は in.h/out.h、データは in.w/out.w。SYSBOARD.H は DL/DH を16ビットとする）
static const REGENTRY sRegsKport[] = {
	{ 0x00, 0, 0 }, { 0x40, 1, 1 }, { 0x42, 2, 2 },
	{ 0x80, 3, 3 }, { 0xC0, 4, 4 }, { 0xC2, 5, 5 }
};

// HuC6230。PSG は 0x100 から2バイトおきに0〜9、ADPCM、PCM は 0x120 から0x10〜0x16（C6230_REG_*）。
// 書き込み専用（SOUNDBOX.H に読み出しのマクロがなく、VLIB.A も out.b だけ）。8ビット幅
static const REGENTRY sRegsC6230[] = {
	{ 0x00, REG_NONE, 0x00 }, { 0x02, REG_NONE, 0x01 }, { 0x04, REG_NONE, 0x02 }, { 0x06, REG_NONE, 0x03 },
	{ 0x08, REG_NONE, 0x04 }, { 0x0A, REG_NONE, 0x05 }, { 0x0C, REG_NONE, 0x06 }, { 0x0E, REG_NONE, 0x07 },
	{ 0x10, REG_NONE, 0x08 }, { 0x12, REG_NONE, 0x09 }, { 0x20, REG_NONE, 0x10 }, { 0x22, REG_NONE, 0x11 },
	{ 0x24, REG_NONE, 0x12 }, { 0x26, REG_NONE, 0x13 }, { 0x28, REG_NONE, 0x14 }, { 0x2A, REG_NONE, 0x15 },
	{ 0x2C, REG_NONE, 0x16 }
};

// HuC6271。書き込み専用、8ビット幅（RAINBOW.H、VLIB.A とも out.b だけ）。
// 番号は C6271_REG_*。SCROLL の上位バイト（0x202）だけ、CPU バスにだけある C6271_REG_SCROLLH（6）
static const REGENTRY sRegsC6271[] = {
	{ 0x00, REG_NONE, 0 }, { 0x02, REG_NONE, 6 }, { 0x04, REG_NONE, 1 }, { 0x08, REG_NONE, 2 },
	{ 0x0C, REG_NONE, 3 }, { 0x10, REG_NONE, 4 }, { 0x14, REG_NONE, 5 }
};

// 拡張バスリセット（IO_IO_RESET。拡張バスとバックアップメモリ拡張バスへのリセット信号。bit0 の ERST）
// 番号は7（システム制御の0〜6の続き。同じ IOC の口に、2つの区画をつなぐため）
// CAUTION: 幅は資料にない。拡張バス上のデバイス（HuC6273 など）と同じ16ビットと推論した
static const REGENTRY sRegsExtReset[] = {
	{ 0x00, 7, 7 }
};

// システム制御（C00〜）。7up A/B のアドレス保持、バックアップ、バージョン、リフレッシュマスク、
// I/Oウェイト設定、K-PORT クロック。番号は0〜6（拡張バスリセットが7）。D00 以降は SYSBOARD.H にあって、FXGA 資料にない
// CAUTION: IO_WAIT（D40）が書き換え可能なら、I/Oのウェイトは固定ではない。今は値を保持するだけで、反映しない
static const REGENTRY sRegsSysCtrl[] = {
	{ 0x00, 0, 0 }, { 0x40, 1, 1 }, { 0x80, 2, 2 }, { 0xC0, 3, 3 },
	{ 0x100, 4, 4 }, { 0x140, 5, 5 }, { 0x180, 6, 6 }
};

// シリアルコントローラ（0720〜）。送受信データ、ステータス/コントロール、割り込みマスク。SYSBOARD.H にだけある
// CAUTION: 幅は不明（16ビットとした）。8251 風と思われるが、資料がない
static const REGENTRY sRegsScu[] = {
	{ 0x00, 0, 0 }, { 0x02, 1, 1 }, { 0x08, 2, 2 }
};

// PTC（0730〜）。カウンタ #0〜#2 とコントロールワード。SYSBOARD.H にだけある
// CAUTION: 幅は不明（16ビットとした）。8253 風と思われるが、資料がない
static const REGENTRY sRegsPtc[] = {
	{ 0x00, 0, 0 }, { 0x02, 1, 1 }, { 0x04, 2, 2 }, { 0x06, 3, 3 }
};

// 割り込みコントローラ（E00〜）。0xE00 は、書くとアドレスエラークリア、読むと割り込みステータス
static const REGENTRY sRegsInterrupt[] = {
	{ 0x00, 0, 0 }, { 0x40, 1, 1 }, { 0x80, 2, 2 }, { 0xC0, 3, 3 }
};

// タイマ（F00〜）。TCR、TMR、DWC（読み出しだけ）
static const REGENTRY sRegsTimer[] = {
	{ 0x00, 0, 0 }, { 0x80, 1, 1 }, { 0xC0, 2, REG_NONE }
};

// HuC6273 のレジスタ（FXGABOAD.WRI 2.4）。番号は c6273_reg.h の C6273_REG_*。
// 0x00 と 0x02 は、書くとコマンドFIFOポート（番号0）、読むとコマンドFIFOステータス（番号1）。
// 0x2E は、書くとステータスコントロール（23）、読むとコンフィグ（24）
// CAUTION: c6273_reg.h にある CMTBUF、TEXBUF、RASTERIZER は、資料のアドレス表にないのでここにはない
static const REGENTRY sRegsC6273[] = {
	{ 0x00, 1, 0 }, { 0x02, 1, 0 }, { 0x04, 2, 2 }, { 0x06, 3, 3 },
	{ 0x08, 4, 4 }, { 0x0A, 5, 5 }, { 0x0C, 6, 6 }, { 0x0E, REG_NONE, 7 },
	{ 0x10, 8, 8 }, { 0x12, 9, 9 }, { 0x14, 10, 10 }, { 0x16, 11, 11 },
	{ 0x18, 12, 12 }, { 0x1A, 13, 13 }, { 0x1C, 14, 14 }, { 0x1E, 15, 15 },
	{ 0x20, 16, 16 }, { 0x22, 17, 17 }, { 0x24, 18, 18 }, { 0x26, 19, 19 },
	{ 0x28, 20, 20 }, { 0x2A, 21, REG_NONE }, { 0x2C, 22, 22 }, { 0x2E, 24, 23 },
	{ 0x30, 25, 25 }, { 0x32, 26, REG_NONE },
	{ 0x3C, 27, 27 }, { 0x40, 28, 28 }, { 0x42, 29, 29 },
	{ 0x60, 30, REG_NONE }, { 0x62, 31, REG_NONE }, { 0x64, 32, REG_NONE }, { 0x66, 33, REG_NONE },
	{ 0x68, 34, REG_NONE }, { 0x6A, 35, REG_NONE }, { 0x6C, 36, REG_NONE }, { 0x6E, 37, REG_NONE },
	{ 0x70, 38, REG_NONE }, { 0x72, 39, REG_NONE }, { 0x74, 40, REG_NONE }, { 0x76, 41, REG_NONE },
	{ 0x78, 42, REG_NONE }, { 0x7A, 43, REG_NONE }, { 0x7C, 44, REG_NONE }, { 0x7E, 45, REG_NONE }
};

// デバッガ・パラレルポート（FXGABOAD.WRI 2.3、8ビット幅）。アドレスの A2、A1 が番号（0、1、2）。
// 3（F800_0006）は資料にないが、A2、A1 で選ぶ範囲なので含める（CAUTION）
static const REGENTRY sRegsPio[] = {
	{ 0x00, 0, 0 }, { 0x02, 1, 1 }, { 0x04, 2, 2 }, { 0x06, 3, 3 }
};

#define	REGS_COUNT(a)	((u32)(sizeof(a) / sizeof((a)[0])))

// AR/DR のデバイスは、区画の先頭の8バイトだけを使う。+0 が AR（読むとSR）、+4 が DR。
// それぞれ +0、+4 が Low、+2、+6 が High（HuC6272 だけが使う）
#define	ARDR_SIZE		(8)

// 資料がなく、実機の読み出し値だけが分かっている領域（SCU、PTC、拡張I/O）は、open にして、取り付けがなければ
// その値を返す。実機（FXGA ボード、FXDB で読んだ）で、SCU と PTC は区画の16バイトすべてが 00、拡張I/O は FF だった
// CAUTION: SCU、PTC は、FXGA ボードではなく PC-FX 本体用のレジスタではないか（SYSBOARD.H にだけ名前がある）。
//          読んで 00 なのは、何もデコードしていないだけの可能性がある。拡張I/O の FF は、拡張バスに何も差して
//          いないときの値（引き上げられている）と考えられる。書き込みの効果は不明なので捨てる
// デバイスの口の決まり。regs が nullptr の REG は、番号をアドレスの bit1 以上（offset >> 1）にする
// （CAUTION: 拡張I/O。資料に並びの記述がない）
struct IODEVINFO {
	BusPortKind		kind;
	u32				width;		// バス幅（ビット）。REG のデバイスのレーンの扱いに使う
	const REGENTRY	*regs;
	u32				regCount;
	bool			open;		// true なら、取り付けがないとき、バスエラーにせず openValue を読ませる（書き込みは捨てる）
	u16				openValue;
};

static const IODEVINFO sDevInfo[BUSDEV_COUNT] = {
	{ BUSPORT_REG, BUS_WIDTH_16, nullptr, 0 },									// BUSDEV_NONE（使わない）
	{ BUSPORT_REG, BUS_WIDTH_16, sRegsKport, REGS_COUNT(sRegsKport) },			// K-PORT
	{ BUSPORT_REG, BUS_WIDTH_8, sRegsC6230, REGS_COUNT(sRegsC6230) },			// HuC6230
	{ BUSPORT_REG, BUS_WIDTH_8, sRegsC6271, REGS_COUNT(sRegsC6271) },			// HuC6271
	{ BUSPORT_ARDR, BUS_WIDTH_16, nullptr, 0 },									// HuC6261
	{ BUSPORT_ARDR, BUS_WIDTH_16, nullptr, 0 },									// HuC6270 #0
	{ BUSPORT_ARDR, BUS_WIDTH_16, nullptr, 0 },									// HuC6270 #1
	{ BUSPORT_ARDR, BUS_WIDTH_16, nullptr, 0 },									// HuC6272（32ビット＝16ビット×2）
	{ BUSPORT_REG, BUS_WIDTH_16, sRegsExtReset, REGS_COUNT(sRegsExtReset) },	// 拡張バスリセット
	{ BUSPORT_REG, BUS_WIDTH_16, sRegsScu, REGS_COUNT(sRegsScu), true, 0x0000 },// シリアルコントローラ
	{ BUSPORT_REG, BUS_WIDTH_16, sRegsPtc, REGS_COUNT(sRegsPtc), true, 0x0000 },// PTC
	{ BUSPORT_REG, BUS_WIDTH_16, sRegsSysCtrl, REGS_COUNT(sRegsSysCtrl) },		// システム制御
	{ BUSPORT_REG, BUS_WIDTH_16, sRegsInterrupt, REGS_COUNT(sRegsInterrupt) },	// 割り込みコントローラ
	{ BUSPORT_REG, BUS_WIDTH_16, sRegsTimer, REGS_COUNT(sRegsTimer) },			// タイマ
	{ BUSPORT_REG, BUS_WIDTH_16, nullptr, 0, true, 0xFFFF },					// 拡張I/O
	{ BUSPORT_REG, BUS_WIDTH_16, sRegsC6273, REGS_COUNT(sRegsC6273) },			// HuC6273 のレジスタ
	{ BUSPORT_MEM, BUS_WIDTH_16, nullptr, 0 },									// HuC6273 のテクスチャバッファ（パック）
	{ BUSPORT_MEM, BUS_WIDTH_16, nullptr, 0 },									// HuC6273 のテクスチャバッファ（アンパック）
	{ BUSPORT_REG, BUS_WIDTH_8, sRegsPio, REGS_COUNT(sRegsPio) }				// PIO
};

//--------------------------------------------------------------------------------------------------
// Core
// Desc		: コンストラクタ
// Param	: 主メモリのサイズ（バイト）。最大 BUS_RAM_MAX
// Return	: なし
//--------------------------------------------------------------------------------------------------
Core::Core(u32 ramSize)
{
	if (ramSize > BUS_RAM_MAX) {
		ramSize = BUS_RAM_MAX;
	}
	mRam.assign(ramSize, 0);
	mRomMask = 0;
	mHandler = nullptr;
	mSupArWatch = nullptr;
	mErrorCount = 0;
	mWait = 0;
	for (u32 i = 0; i < BUSDEV_COUNT; i++) {
		mReg[i] = nullptr;
		mArDr[i] = nullptr;
		mMem[i] = nullptr;
	}
}
//--------------------------------------------------------------------------------------------------
// ~Core
// Desc		: デストラクタ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
Core::~Core()
{
}
//--------------------------------------------------------------------------------------------------
// setMemoryMode
// Desc		: メモリモードで主メモリを作り直す（内容は0になる）
// Param	: メモリモード
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::setMemoryMode(u32 mode)
{
	mRam.assign(RamSizeFromMode(mode), 0);
}
//--------------------------------------------------------------------------------------------------
// setRom
// Desc		: ROMイメージを設定する。サイズは2のべき乗に切り上げて、足りない分は0xFFで埋める
// Param	: イメージ
//			: サイズ（バイト）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::setRom(const u8 *data, u32 size)
{
	u32 cap = 1;
	while (cap < size) {
		cap <<= 1;
	}
	mRom.assign(cap, 0xFF);
	if (data != nullptr && size > 0) {
		memcpy(mRom.data(), data, size);
	}
	mRomMask = cap - 1;
}
//--------------------------------------------------------------------------------------------------
// attachReg
// Desc		: レジスタ番号で受けるデバイスの口を取り付ける。nullptr で外す
// Param	: デバイス
//			: 口
// Return	: 取り付けた（外した）なら true。デバイスの口の種類が合わないときは、何もせず false
//--------------------------------------------------------------------------------------------------
bool Core::attachReg(BusDevice device, IRegPort *port)
{
	if ((device <= BUSDEV_NONE) ||
		(device >= BUSDEV_COUNT) ||
		(sDevInfo[device].kind != BUSPORT_REG)) {
		return (false);
	}
	mReg[device] = port;
	return (true);
}
//--------------------------------------------------------------------------------------------------
// attachArDr
// Desc		: AR（SR）とDRで受けるデバイスの口を取り付ける。nullptr で外す
// Param	: デバイス
//			: 口
// Return	: 取り付けた（外した）なら true。デバイスの口の種類が合わないときは、何もせず false
//--------------------------------------------------------------------------------------------------
bool Core::attachArDr(BusDevice device, IArDrPort *port)
{
	if ((device <= BUSDEV_NONE) ||
		(device >= BUSDEV_COUNT) ||
		(sDevInfo[device].kind != BUSPORT_ARDR)) {
		return (false);
	}
	mArDr[device] = port;
	return (true);
}
//--------------------------------------------------------------------------------------------------
// attachMem
// Desc		: メモリのように受けるデバイス内部の領域の口を取り付ける。nullptr で外す
// Param	: デバイス
//			: 口
// Return	: 取り付けた（外した）なら true。デバイスの口の種類が合わないときは、何もせず false
//--------------------------------------------------------------------------------------------------
bool Core::attachMem(BusDevice device, IMemPort *port)
{
	if ((device <= BUSDEV_NONE) ||
		(device >= BUSDEV_COUNT) ||
		(sDevInfo[device].kind != BUSPORT_MEM)) {
		return (false);
	}
	mMem[device] = port;
	return (true);
}
//--------------------------------------------------------------------------------------------------
// setErrorHandler
// Desc		: バスエラーの通知先を設定する。nullptr なら通知しない（数えるだけ）
// Param	: ハンドラ
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::setErrorHandler(IBusErrorHandler *handler)
{
	mHandler = handler;
}
//--------------------------------------------------------------------------------------------------
// setSupArWatch
// Desc		: HuC6270 の AR 書き込みの通知先を設定する。nullptr なら通知しない
// Param	: 通知先
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::setSupArWatch(ISupArWatch *watch)
{
	mSupArWatch = watch;
}
//--------------------------------------------------------------------------------------------------
// read8 
// Desc		: メモリ空間の読み出し（8bit）
// Param	: アドレス
// Return	: 読み出した値
//--------------------------------------------------------------------------------------------------
u8 Core::read8(u32 addr)
{
	return ((u8)ReadMem(addr, 1));
}
//--------------------------------------------------------------------------------------------------
// read16
// Desc		: メモリ空間の読み出し（16bit）
// Param	: アドレス
// Return	: 読み出した値
//--------------------------------------------------------------------------------------------------
u16 Core::read16(u32 addr)
{
	return ((u16)ReadMem(addr, 2));
}
//--------------------------------------------------------------------------------------------------
// read32
// Desc		: メモリ空間の読み出し（32bit）
// Param	: アドレス
// Return	: 読み出した値
//--------------------------------------------------------------------------------------------------
u32 Core::read32(u32 addr)
{
	return (ReadMem(addr, 4));
}
//--------------------------------------------------------------------------------------------------
// write8 
// Desc		: メモリ空間の書き込み（8bit）
// Param	: アドレス
//			: 書き込む値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::write8(u32 addr, u8 data)
{
	WriteMem(addr, data, 1);
}
//--------------------------------------------------------------------------------------------------
// write16 
// Desc		: メモリ空間の書き込み（16bit）
// Param	: アドレス
//			: 書き込む値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::write16(u32 addr, u16 data)
{
	WriteMem(addr, data, 2);
}
//--------------------------------------------------------------------------------------------------
// write32 
// Desc		: メモリ空間の書き込み（32bit）
// Param	: アドレス
//			: 書き込む値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::write32(u32 addr, u32 data)
{
	WriteMem(addr, data, 4);
}
//--------------------------------------------------------------------------------------------------
// in8
// Desc		: I/O空間の読み出し（8bit）
// Param	: アドレス
// Return	: 読み出した値
//--------------------------------------------------------------------------------------------------
u8 Core::in8(u32 addr)
{
	return ((u8)ReadIo(addr, 1));
}
//--------------------------------------------------------------------------------------------------
// in16
// Desc		: I/O空間の読み出し（16bit）
// Param	: アドレス
// Return	: 読み出した値
//--------------------------------------------------------------------------------------------------
u16 Core::in16(u32 addr)
{
	return ((u16)ReadIo(addr, 2));
}
//--------------------------------------------------------------------------------------------------
// in32
// Desc		: I/O空間の読み出し（32bit）
// Param	: アドレス
// Return	: 読み出した値
//--------------------------------------------------------------------------------------------------
u32 Core::in32(u32 addr)
{
	return (ReadIo(addr, 4));
}
//--------------------------------------------------------------------------------------------------
// out8 
// Desc		: I/O空間の書き込み（8bit）
// Param	: アドレス
//			: 書き込む値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::out8(u32 addr, u8 data)
{
	WriteIo(addr, data, 1);
}
//--------------------------------------------------------------------------------------------------
// out16
// Desc		: I/O空間の書き込み（16bit）
// Param	: アドレス
//			: 書き込む値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::out16(u32 addr, u16 data)
{
	WriteIo(addr, data, 2);
}
//--------------------------------------------------------------------------------------------------
// out32
// Desc		: I/O空間の書き込み（32bit）
// Param	: アドレス
//			: 書き込む値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::out32(u32 addr, u32 data)
{
	WriteIo(addr, data, 4);
}
//--------------------------------------------------------------------------------------------------
// waitCycles
// Desc		: 最後に呼んでからの待ちサイクルを返して、0に戻す
// Param	: なし
// Return	: 待ちサイクル
//--------------------------------------------------------------------------------------------------
u32 Core::waitCycles()
{
	u32 w = mWait;
	mWait = 0;
	return (w);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// DecodeIo
// Desc		: I/O空間のアドレスを変換する
// Param	: I/O空間のアドレス
//			: 結果
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::DecodeIo(u32 addr, BUSTARGET *out)
{
	out->kind = BUSTGT_IO_RESERVED;
	out->device = BUSDEV_NONE;
	out->offset = addr;

	// イメージは、元のアドレスに直す
	if ((addr >= BUS_IO_SPACE_IMAGE_BASE) && (addr < BUS_IO_SPACE_IMAGE_END)) {
		addr -= BUS_IO_SPACE_IMAGE_BASE;
	}
	if (addr >= BUS_IO_SPACE_END) {
		return;
	}

	// 表の最後から、アドレス以下の先頭を探す
	u32 i = IO_MAP_COUNT;
	while (i > 0) {
		i--;
		if (sIoMap[i].base <= addr) {
			if (sIoMap[i].device != BUSDEV_NONE) {
				out->kind = BUSTGT_IO;
				out->device = sIoMap[i].device;
				out->offset = addr - sIoMap[i].base;
			}
			return;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// DecodeMem
// Desc		: メモリ空間のアドレスを変換する
// Param	: メモリ空間のアドレス
//			: 結果
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::DecodeMem(u32 addr, BUSTARGET *out)
{
	out->kind = BUSTGT_RESERVED;
	out->device = BUSDEV_NONE;
	out->offset = addr;

	if (addr < BUS_RAM_MAX) {

		// 主メモリ（BUS_RAM_BASE は0）
		out->kind = BUSTGT_DRAM;
		out->offset = addr - BUS_RAM_BASE;
	}
	else if ((addr >= BUS_IOIMAGE_BASE) && (addr < BUS_IOIMAGE_END)) {

		// I/Oイメージ。I/O空間のアドレスに直して変換する
		DecodeIo(addr - BUS_IOIMAGE_BASE, out);
	}
	else if ((addr >= BUS_WIN_READ_BASE) && (addr < BUS_WIN_END)) {

		// 窓。A がリード、B がライト（bit28）。デバイスは bit27-26
		bool isWrite = ((addr & 0x10000000u) != 0);
		out->kind = isWrite ? BUSTGT_WIN_WRITE : BUSTGT_WIN_READ;
		out->device = sWinDevice[(addr >> BUS_WIN_DEV_SHIFT) & (BUS_WIN_COUNT - 1)];
		out->offset = addr & (BUS_WIN_SIZE - 1);
	}
	else if ((addr >= BUS_PIO_BASE) && ((addr - BUS_PIO_BASE) < BUS_PIO_SIZE)) {

		// デバッガ・パラレルポート（メモリ空間だけ）
		out->kind = BUSTGT_IO;
		out->device = BUSDEV_PIO;
		out->offset = addr - BUS_PIO_BASE;
	}
	else if (addr >= BUS_ROM_BASE) {
		out->kind = BUSTGT_ROM;
		out->offset = addr & (BUS_ROM_IMAGE_SIZE - 1);
	}
}
//--------------------------------------------------------------------------------------------------
// RamSizeFromMode
// Desc		: メモリモードから主メモリのサイズを求める
// Param	: メモリモード（0=2MB、1=4MB、2=8MB、3=16MB）
// Return	: サイズ（バイト）。範囲外のモードは既定の2MB
//--------------------------------------------------------------------------------------------------
u32 Core::RamSizeFromMode(u32 mode)
{
	if (mode >= BUS_MEMMODE_COUNT) {
		return (BUS_RAM_DEFAULT);
	}
	return (BUS_RAM_DEFAULT << mode);
}
//--------------------------------------------------------------------------------------------------
// IsRamRange
// Desc		: 取り付けた主メモリの中に、アクセスが収まるか
//			: offset + width は足さない（アドレスの上限で一周して、範囲内に見えるのを避ける）
// Param	: 主メモリの先頭からのバイト数
//			: アクセス幅（バイト数）
// Return	: 収まるなら true
//--------------------------------------------------------------------------------------------------
bool Core::IsRamRange(u32 offset, u32 width)
{
	u32 size = (u32)mRam.size();
	return ((offset < size) && (width <= size - offset));
}
//--------------------------------------------------------------------------------------------------
// ReadMem
// Desc		: メモリ空間の読み出し。アドレスを変換して、領域ごとに振り分ける
//			: 主メモリは、ホストがリトルエンディアンなことを前提に memcpy で読む
// Param	: アドレス
//			: アクセス幅（バイト数）
// Return	: 読み出した値。バスエラーなら0
//--------------------------------------------------------------------------------------------------
u32 Core::ReadMem(u32 addr, u32 width)
{
	BUSTARGET t;
	DecodeMem(addr, &t);

	if (t.kind == BUSTGT_DRAM) {
		if (IsRamRange(t.offset, width)) {
			u32 v = 0;
			memcpy(&v, &mRam[t.offset], width);
			return (v);
		}
		Error(BUSERR_RESERVED_MEM, BUSACC_READ, addr, width, 0);
		return (0);
	}
	if ((t.kind == BUSTGT_ROM) && !mRom.empty()) {
		return (ReadRom(t.offset, width));
	}
	if ((t.kind == BUSTGT_IO) && IsAttached(t.device)) {
		return (IoRead(t.device, t.offset, width, BUSACC_READ, addr));
	}
	if ((t.kind == BUSTGT_WIN_READ) && IsAttached(t.device)) {
		return (WinRead(t.device, addr, width));
	}

	// 取り付けのないデバイスの領域、窓、Reserved、ROM未設定
	Unattached(&t, BUSACC_READ, addr, width, 0);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// WriteMem
// Desc		: メモリ空間の書き込み。アドレスを変換して、領域ごとに振り分ける
// Param	: アドレス
//			: 書き込む値
//			: アクセス幅（バイト数）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::WriteMem(u32 addr, u32 data, u32 width)
{
	BUSTARGET t;
	DecodeMem(addr, &t);

	if (t.kind == BUSTGT_DRAM) {
		if (IsRamRange(t.offset, width)) {
			memcpy(&mRam[t.offset], &data, width);
			return;
		}
		Error(BUSERR_RESERVED_MEM, BUSACC_WRITE, addr, width, data);
		return;
	}
	if ((t.kind == BUSTGT_ROM) && !mRom.empty()) {

		// ROMへの書き込みは捨てる。アクセス時間はかかる
		mWait += BUS_WAIT_ROM * (width == 4 ? 2 : 1);
		Error(BUSERR_ROM_WRITE, BUSACC_WRITE, addr, width, data);
		return;
	}
	if ((t.kind == BUSTGT_IO) && IsAttached(t.device)) {
		IoWrite(t.device, t.offset, data, width, BUSACC_WRITE, addr);
		return;
	}
	if ((t.kind == BUSTGT_WIN_WRITE) && IsAttached(t.device)) {
		WinWrite(t.device, addr, data, width);
		return;
	}
	Unattached(&t, BUSACC_WRITE, addr, width, data);
}
//--------------------------------------------------------------------------------------------------
// ReadIo
// Desc		: I/O空間の読み出し（IN命令）
// Param	: I/O空間のアドレス
//			: アクセス幅（バイト数）
// Return	: 読み出した値。バスエラーなら0
//--------------------------------------------------------------------------------------------------
u32 Core::ReadIo(u32 addr, u32 width)
{
	BUSTARGET t;
	DecodeIo(addr, &t);
	if ((t.kind == BUSTGT_IO) && IsAttached(t.device)) {
		return (IoRead(t.device, t.offset, width, BUSACC_IN, addr));
	}
	Unattached(&t, BUSACC_IN, addr, width, 0);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// WriteIo
// Desc		: I/O空間の書き込み（OUT命令）
// Param	: I/O空間のアドレス
//			: 書き込む値
//			: アクセス幅（バイト数）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::WriteIo(u32 addr, u32 data, u32 width)
{
	BUSTARGET t;
	DecodeIo(addr, &t);
	if ((t.kind == BUSTGT_IO) && IsAttached(t.device)) {
		IoWrite(t.device, t.offset, data, width, BUSACC_OUT, addr);
		return;
	}
	Unattached(&t, BUSACC_OUT, addr, width, data);
}
//--------------------------------------------------------------------------------------------------
// ReadRom
// Desc		: ROMの読み出し。16ビット幅なので、32ビットは2回ぶんの待ちになる。
//			: ROMのサイズがイメージ（1Mバイト）より小さいときは、そのサイズでくり返す
// Param	: 1Mバイトのイメージの中の位置
//			: アクセス幅（バイト数）
// Return	: 読み出した値
//--------------------------------------------------------------------------------------------------
u32 Core::ReadRom(u32 offset, u32 width)
{
	mWait += BUS_WAIT_ROM * (width == 4 ? 2 : 1);

	u32 v = 0;
	for (u32 i = 0; i < width; i++) {
		v |= (u32)mRom[(offset + i) & mRomMask] << (8 * i);
	}
	return (v);
}
//--------------------------------------------------------------------------------------------------
// AddIoWait
// Desc		: I/Oアクセスの待ちを足す
// Param	: デバイス
//			: アクセスの回数（デバイスのバス幅に分けた数）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::AddIoWait(BusDevice device, u32 count)
{
	if (device == BUSDEV_EXT_IO) {
		mWait += BUS_WAIT_EXT * count;
		return;
	}
	if (device == BUSDEV_PIO) {
		mWait += BUS_WAIT_PIO * count;
		return;
	}
	mWait += BUS_WAIT_IO * count;
}
//--------------------------------------------------------------------------------------------------
// FindReg
// Desc		: デバイスのレジスタ表から、区画の中のアドレスに合うレジスタ番号を探す
// Param	: デバイス
//			: 区画の先頭からのバイト数
//			: 書き込みなら true
//			: レジスタ番号の格納先（REG_NONE は、その向きのレジスタがない）
// Return	: 表にあれば true。なければ false（Reserved）
//--------------------------------------------------------------------------------------------------
bool Core::FindReg(BusDevice device, u32 offset, bool isWrite, s32 *no)
{
	const IODEVINFO *info = &sDevInfo[device];

	if (info->regs == nullptr) {
		*no = (s32)(offset >> 1);
		return (true);
	}
	for (u32 i = 0; i < info->regCount; i++) {
		if (info->regs[i].offset == offset) {
			*no = isWrite ? info->regs[i].wrNo : info->regs[i].rdNo;
			return (true);
		}
	}
	return (false);
}
//--------------------------------------------------------------------------------------------------
// WinOffset
// Desc		: ビットストリング用の窓へのアクセスを、デバイスの区画の中のアドレスに直す。
//			: 窓は DR（区画の +4）に当たる。窓の中のアドレスは見ない。
//			: ただし HuC6272 だけは、アドレスの bit1 が1のとき DR の High（+6）に当たる。
//			: 下位バイトか上位バイトかは、アドレスの bit0
// Param	: デバイス
//			: CPUが出したアドレス
// Return	: デバイスの区画の中のアドレス
//--------------------------------------------------------------------------------------------------
u32 Core::WinOffset(BusDevice device, u32 addr)
{
	u32 off = 4 + (addr & 1);
	if (device == BUSDEV_C6272) {
		off += (addr & 2);
	}
	return (off);
}
//--------------------------------------------------------------------------------------------------
// WinRead
// Desc		: ビットストリング用の窓の読み出し（A000_0000〜）。DR を読む。32ビットは16ビット2回（下位が先）。
//			: ウェイトは16ビットごとに I/O と同じ
// Param	: デバイス（取り付けてあるもの）
//			: CPUが出したアドレス
//			: アクセス幅（バイト数）
// Return	: 読み出した値
//--------------------------------------------------------------------------------------------------
u32 Core::WinRead(BusDevice device, u32 addr, u32 width)
{
	bool reserved = false;

	if (width == 4) {
		u32 lo = IoReadHalf(device, WinOffset(device, addr), 2, &reserved);
		u32 hi = IoReadHalf(device, WinOffset(device, addr + 2), 2, &reserved);
		return (lo | (hi << 16));
	}
	return (IoReadHalf(device, WinOffset(device, addr), width, &reserved));
}
//--------------------------------------------------------------------------------------------------
// WinWrite
// Desc		: ビットストリング用の窓への書き込み（B000_0000〜）。DR に書く。分け方は WinRead と同じ
// Param	: デバイス（取り付けてあるもの）
//			: CPUが出したアドレス
//			: 書き込む値
//			: アクセス幅（バイト数）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::WinWrite(BusDevice device, u32 addr, u32 data, u32 width)
{
	bool reserved = false;

	if (width == 4) {
		IoWriteHalf(device, WinOffset(device, addr), data & 0xFFFF, 2, &reserved);
		IoWriteHalf(device, WinOffset(device, addr + 2), data >> 16, 2, &reserved);
		return;
	}
	IoWriteHalf(device, WinOffset(device, addr), data, width, &reserved);
}
//--------------------------------------------------------------------------------------------------
// IsAttached
// Desc		: デバイスの口が取り付けてあるか
// Param	: デバイス
// Return	: 取り付けてあれば true（open のデバイスは、取り付けがなくても true）
//--------------------------------------------------------------------------------------------------
bool Core::IsAttached(BusDevice device)
{
	return (sDevInfo[device].open || IsPortSet(device));
}
//--------------------------------------------------------------------------------------------------
// IsPortSet
// Desc		: デバイスの口が、実際に取り付けてあるか（open かどうかは見ない）
// Param	: デバイス
// Return	: 取り付けてあれば true
//--------------------------------------------------------------------------------------------------
bool Core::IsPortSet(BusDevice device)
{
	switch (sDevInfo[device].kind) {
	case BUSPORT_REG:
		return (mReg[device] != nullptr);
	case BUSPORT_ARDR:
		return (mArDr[device] != nullptr);
	default:
		return (mMem[device] != nullptr);
	}
}
//--------------------------------------------------------------------------------------------------
// IoRead
// Desc		: デバイスの読み出し。32ビットは16ビット2回（下位が先）に分ける。
//			: デバイスの区画の中でレジスタにない場所は、Reserved のバスエラーにして0を返す
// Param	: デバイス（取り付けてあるもの）
//			: デバイスの先頭からのバイト数
//			: アクセス幅（バイト数）
//			: アクセスの種類（バスエラーの通知用）
//			: CPUが出したアドレス（バスエラーの通知用）
// Return	: 読み出した値
//--------------------------------------------------------------------------------------------------
u32 Core::IoRead(BusDevice device, u32 offset, u32 width, BusAccess access, u32 addr)
{
	bool reserved = false;
	u32 v;

	if (width == 4) {
		bool reservedHi = false;
		u32 lo = IoReadHalf(device, offset, 2, &reserved);
		u32 hi = IoReadHalf(device, offset + 2, 2, &reservedHi);
		v = lo | (hi << 16);
		reserved = reserved || reservedHi;
	}
	else {
		v = IoReadHalf(device, offset, width, &reserved);
	}
	if (reserved) {
		Error(BUSERR_RESERVED_IO, access, addr, width, 0);
		return (0);
	}
	return (v);
}
//--------------------------------------------------------------------------------------------------
// IoWrite
// Desc		: デバイスへの書き込み。分け方は IoRead と同じ
// Param	: デバイス（取り付けてあるもの）
//			: デバイスの先頭からのバイト数
//			: 書き込む値
//			: アクセス幅（バイト数）
//			: アクセスの種類（バスエラーの通知用）
//			: CPUが出したアドレス（バスエラーの通知用）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::IoWrite(BusDevice device, u32 offset, u32 data, u32 width, BusAccess access, u32 addr)
{
	bool reserved = false;

	if (width == 4) {
		bool reservedHi = false;
		IoWriteHalf(device, offset, data & 0xFFFF, 2, &reserved);
		IoWriteHalf(device, offset + 2, data >> 16, 2, &reservedHi);
		reserved = reserved || reservedHi;
	}
	else {
		IoWriteHalf(device, offset, data, width, &reserved);
	}
	if (reserved) {
		Error(BUSERR_RESERVED_IO, access, addr, width, data);
	}
}
//--------------------------------------------------------------------------------------------------
// IoReadHalf
// Desc		: 16ビット以下の読み出し。デバイスのバス幅に合わせる。
//			: 8ビット幅のデバイスは、偶数アドレスのレジスタをD7-D0で読む（16ビットのアクセスも1回）。
//			: 奇数アドレスのD15-D8は、デバイスに届かない（CAUTION）
//			: 16ビット幅のデバイスへの8ビットは、16ビットで読んで、バイトを選ぶ
// Param	: デバイス
//			: デバイスの先頭からのバイト数
//			: アクセス幅（1か2）
//			: 区画の中にない場所なら true になる（呼ぶ前に false にしておく）
// Return	: 読み出した値
//--------------------------------------------------------------------------------------------------
u32 Core::IoReadHalf(BusDevice device, u32 offset, u32 width, bool *reserved)
{
	if (sDevInfo[device].width == BUS_WIDTH_8) {
		if (width == 1 && (offset & 1)) {
			AddIoWait(device, 1);
			return (0);
		}
		u32 v = DeviceRead(device, offset & ~1u, reserved);
		if (!*reserved) {
			AddIoWait(device, 1);
		}
		return (v & 0xFF);
	}

	u32 v = DeviceRead(device, offset & ~1u, reserved);
	if (*reserved) {
		return (0);
	}
	AddIoWait(device, 1);
	if (width == 2) {
		return (v);
	}
	if (offset & 1) {
		return ((v >> 8) & 0xFF);
	}
	return (v & 0xFF);
}
//--------------------------------------------------------------------------------------------------
// IoWriteHalf
// Desc		: 16ビット以下の書き込み。分け方は IoReadHalf と同じ。
//			: 16ビット幅のデバイスへの8ビットは、そのバイト側にだけ値が入り、反対側は0（CAUTION）
// Param	: デバイス
//			: デバイスの先頭からのバイト数
//			: 書き込む値
//			: アクセス幅（1か2）
//			: 区画の中にない場所なら true になる（呼ぶ前に false にしておく）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::IoWriteHalf(BusDevice device, u32 offset, u32 data, u32 width, bool *reserved)
{
	if (sDevInfo[device].width == BUS_WIDTH_8) {
		if (width == 1 && (offset & 1)) {
			AddIoWait(device, 1);
			return;
		}
		DeviceWrite(device, offset & ~1u, (u16)(data & 0xFF), reserved);
		if (!*reserved) {
			AddIoWait(device, 1);
		}
		return;
	}

	u32 v = data & 0xFFFF;
	if (width == 1) {
		v = (data & 0xFF) << ((offset & 1) * 8);
	}
	DeviceWrite(device, offset & ~1u, (u16)v, reserved);
	if (!*reserved) {
		AddIoWait(device, 1);
	}
}
//--------------------------------------------------------------------------------------------------
// DeviceRead
// Desc		: 偶数アドレスから、デバイスの口を呼んで16ビットを読む。
//			: アドレスを、デバイスの種類ごとのレジスタ番号（AR/DR）に変換するのはここ
// Param	: デバイス（取り付けてあるもの）
//			: デバイスの先頭からのバイト数（偶数）
//			: 区画の中にない場所なら true になる
// Return	: 読み出した値
//--------------------------------------------------------------------------------------------------
u32 Core::DeviceRead(BusDevice device, u32 offset, bool *reserved)
{
	const IODEVINFO *info = &sDevInfo[device];

	if (info->open && !IsPortSet(device)) {
		return (info->openValue);
	}

	switch (info->kind) {
	case BUSPORT_REG: {
		s32 no;
		if (!FindReg(device, offset, false, &no)) {
			*reserved = true;
			return (0);
		}
		if (no == REG_NONE) {
			return (0);
		}
		return (mReg[device]->readReg((u32)no));
	}
	case BUSPORT_ARDR:
		if (offset >= ARDR_SIZE) {
			*reserved = true;
			return (0);
		}
		if (offset & 4) {
			return (mArDr[device]->readDR((offset >> 1) & 1));
		}
		return (mArDr[device]->readSR((offset >> 1) & 1));
	default:
		return (mMem[device]->readMem(offset));
	}
}
//--------------------------------------------------------------------------------------------------
// DeviceWrite
// Desc		: 偶数アドレスへ、デバイスの口を呼んで16ビットを書く
// Param	: デバイス（取り付けてあるもの）
//			: デバイスの先頭からのバイト数（偶数）
//			: 書き込む値
//			: 区画の中にない場所なら true になる
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::DeviceWrite(BusDevice device, u32 offset, u16 data, bool *reserved)
{
	const IODEVINFO *info = &sDevInfo[device];

	if (info->open && !IsPortSet(device)) {
		return;
	}

	switch (info->kind) {
	case BUSPORT_REG: {
		s32 no;
		if (!FindReg(device, offset, true, &no)) {
			*reserved = true;
			return;
		}
		if (no != REG_NONE) {
			mReg[device]->writeReg((u32)no, data);
		}
		return;
	}
	case BUSPORT_ARDR:
		if (offset >= ARDR_SIZE) {
			*reserved = true;
			return;
		}
		if (offset & 4) {
			mArDr[device]->writeDR((offset >> 1) & 1, data);
		}
		else {
			if ((mSupArWatch != nullptr) && ((offset & 2) == 0)) {
				if (device == BUSDEV_C6270A) {
					mSupArWatch->onArWrite(0, data);
				}
				else if (device == BUSDEV_C6270B) {
					mSupArWatch->onArWrite(1, data);
				}
			}
			mArDr[device]->writeAR((offset >> 1) & 1, data);
		}
		return;
	default:
		mMem[device]->writeMem(offset, data);
		return;
	}
}
//--------------------------------------------------------------------------------------------------
// Unattached
// Desc		: 主メモリ、ROM、取り付けたデバイス以外の領域へのアクセス。すべてバスエラーにする
//			: 領域の種類で、エラーの種類を決める
// Param	: アドレス変換の結果
//			: アクセスの種類
//			: CPUが出したアドレス
//			: アクセス幅（バイト数）
//			: 書き込みデータ（読み出しは0）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::Unattached(const BUSTARGET *target, BusAccess access, u32 addr, u32 width, u32 data)
{
	bool isWrite = (access == BUSACC_WRITE || access == BUSACC_OUT);

	switch (target->kind) {
	case BUSTGT_IO:

		// デバイスの領域（まだつながっていない）
		Error(BUSERR_NOT_ATTACHED, access, addr, width, data);
		break;

	case BUSTGT_IO_RESERVED:
		Error(BUSERR_RESERVED_IO, access, addr, width, data);
		break;

	case BUSTGT_WIN_READ:
	case BUSTGT_WIN_WRITE:

		// CAUTION: 向きが逆のアクセス（リードの窓へのライトなど）は資料に無い。Reserved にしている
		if ((target->kind == BUSTGT_WIN_WRITE) == isWrite) {
			Error(BUSERR_NOT_ATTACHED, access, addr, width, data);
		}
		else {
			Error(BUSERR_RESERVED_MEM, access, addr, width, data);
		}
		break;
	case BUSTGT_ROM:

		// ROM未設定
		Error(BUSERR_NOT_ATTACHED, access, addr, width, data);
		break;

	default:
		Error(BUSERR_RESERVED_MEM, access, addr, width, data);
		break;
	}
}
//--------------------------------------------------------------------------------------------------
// Error
// Desc		: バスエラーを数えて、ハンドラへ通知する
// Param	: 種類
//			: アクセスの種類
//			: CPUが出したアドレス
//			: アクセス幅（バイト数）
//			: 書き込みデータ
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::Error(BusErrorReason reason, BusAccess access, u32 addr, u32 width, u32 data)
{
	mErrorCount++;
	if (mHandler == nullptr) {
		return;
	}

	BUSERROR e;
	e.reason = reason;
	e.write = (access == BUSACC_WRITE || access == BUSACC_OUT);
	e.io = (access == BUSACC_IN || access == BUSACC_OUT);
	e.addr = addr;
	e.width = width;
	e.data = data;
	mHandler->onBusError(&e);
}

}	// bus
}	// c62emu

