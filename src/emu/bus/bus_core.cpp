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
	{ 0x00000100u, BUSDEV_HUC6230 },
	{ 0x00000200u, BUSDEV_HUC6271 },
	{ 0x00000300u, BUSDEV_HUC6261 },
	{ 0x00000400u, BUSDEV_HUC6270A },
	{ 0x00000500u, BUSDEV_HUC6270B },
	{ 0x00000600u, BUSDEV_HUC6272 },
	{ 0x00000700u, BUSDEV_SOFT_RESET },
	{ 0x00000800u, BUSDEV_NONE },			// 0800〜0BFF
	{ 0x00000C00u, BUSDEV_SYSTEM_CTRL },
	{ 0x00000D00u, BUSDEV_NONE },
	{ 0x00000E00u, BUSDEV_INTERRUPT },
	{ 0x00000F00u, BUSDEV_TIMER },
	{ 0x00001000u, BUSDEV_NONE },			// 1000〜3F_FFFF
	{ 0x00400000u, BUSDEV_EXT_IO },			// 40_0000〜40_00FF
	{ 0x00400100u, BUSDEV_NONE },			// 拡張I/O（Reserved）
	{ 0x00500000u, BUSDEV_HUC6273 },		// 50_0000〜5F_FFFF
	{ 0x00600000u, BUSDEV_NONE },			// 60_0000〜3FFF_FFFF（拡張I/O の Reserved を含む）
};
#define	IO_MAP_COUNT	((u32)(sizeof(sIoMap) / sizeof(sIoMap[0])))

// ビットストリング用の窓の中のデバイス（bit27-26 の値で引く）
static const BusDevice sWinDevice[BUS_WIN_COUNT] = {
	BUSDEV_HUC6261, BUSDEV_HUC6270A, BUSDEV_HUC6270B, BUSDEV_HUC6272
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
	mErrorCount = 0;
	mWait = 0;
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
// read8、read16、read32
// Desc		: メモリ空間の読み出し
// Param	: アドレス
// Return	: 読み出した値
//--------------------------------------------------------------------------------------------------
u8 Core::read8(u32 addr)
{
	return ((u8)ReadMem(addr, 1));
}
u16 Core::read16(u32 addr)
{
	return ((u16)ReadMem(addr, 2));
}
u32 Core::read32(u32 addr)
{
	return (ReadMem(addr, 4));
}
//--------------------------------------------------------------------------------------------------
// write8、write16、write32
// Desc		: メモリ空間の書き込み
// Param	: アドレス
//			: 書き込む値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::write8(u32 addr, u8 data)
{
	WriteMem(addr, data, 1);
}
void Core::write16(u32 addr, u16 data)
{
	WriteMem(addr, data, 2);
}
void Core::write32(u32 addr, u32 data)
{
	WriteMem(addr, data, 4);
}
//--------------------------------------------------------------------------------------------------
// in8、in16、in32
// Desc		: I/O空間の読み出し
// Param	: アドレス
// Return	: 読み出した値
//--------------------------------------------------------------------------------------------------
u8 Core::in8(u32 addr)
{
	return ((u8)ReadIo(addr, 1));
}
u16 Core::in16(u32 addr)
{
	return ((u16)ReadIo(addr, 2));
}
u32 Core::in32(u32 addr)
{
	return (ReadIo(addr, 4));
}
//--------------------------------------------------------------------------------------------------
// out8、out16、out32
// Desc		: I/O空間の書き込み
// Param	: アドレス
//			: 書き込む値
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::out8(u32 addr, u8 data)
{
	WriteIo(addr, data, 1);
}
void Core::out16(u32 addr, u16 data)
{
	WriteIo(addr, data, 2);
}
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
	else if (addr >= BUS_IOIMAGE_BASE && addr < BUS_IOIMAGE_END) {

		// I/Oイメージ。I/O空間のアドレスに直して変換する
		DecodeIo(addr - BUS_IOIMAGE_BASE, out);
	}
	else if (addr >= BUS_WIN_READ_BASE && addr < BUS_WIN_END) {

		// 窓。A がリード、B がライト（bit28）。デバイスは bit27-26
		bool isWrite = ((addr & 0x10000000u) != 0);
		out->kind = isWrite ? BUSTGT_WIN_WRITE : BUSTGT_WIN_READ;
		out->device = sWinDevice[(addr >> BUS_WIN_DEV_SHIFT) & (BUS_WIN_COUNT - 1)];
		out->offset = addr & (BUS_WIN_SIZE - 1);
	}
	else if (addr >= BUS_PIO_BASE && addr - BUS_PIO_BASE < BUS_PIO_SIZE) {

		// デバッガ・パラレルポート（メモリ空間だけ）
		out->kind = BUSTGT_IO;
		out->device = BUSDEV_DBPIO;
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
	if (t.kind == BUSTGT_ROM && !mRom.empty()) {
		return (ReadRom(t.offset, width));
	}

	// デバイスのある領域、Reserved、ROM未設定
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
	if (t.kind == BUSTGT_ROM && !mRom.empty()) {

		// ROMへの書き込みは捨てる。アクセス時間はかかる
		mWait += BUS_WAIT_ROM * (width == 4 ? 2 : 1);
		Error(BUSERR_ROM_WRITE, BUSACC_WRITE, addr, width, data);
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
// Unattached
// Desc		: 主メモリとROM以外の領域へのアクセス。デバイスをつなぐまでは、すべてバスエラーにする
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
