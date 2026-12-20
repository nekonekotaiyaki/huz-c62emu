//--------------------------------------------------------------------------------------------------
// File		: bus_core.h
// Desc		: PC-FXGA ボードのシステムバス（CPUから見たメモリマップ）
//
// アクセスごとに、アドレスを DecodeMem、DecodeIo で「領域・デバイス・オフセット」に変換して、
// 領域ごとに振り分ける。主メモリとROMは、ここで読み書きする。
// デバイスは、口（IRegPort、IArDrPort、IMemPort）を attach() で差し込む。デバイスはアドレスを知らない。
// バスが、アドレスを「デバイス、レジスタ番号（AR/DR）」に変換して、口を呼ぶ。デバイスのバス幅に合わせて、
// アクセスを分ける。
// 範囲外のアクセスはバスエラーとして、IBusErrorHandler へ通知する（CPUを止めるのは受け取った側）。
//
// 【資料にない、または推測で決めた点（CAUTION の一覧）】
//   - Reserved、取り付けなしの読み出しは0。書き込みは捨てる
//   - SCU、PTC、拡張I/O は「open」。取り付けがなければ、バスエラーにせず、実機で読んだ値を返す
//     （SCU と PTC は 0、拡張I/O は FFFF。区画の全体。書き込みは捨てる）。PC-FX 本体用のレジスタで、
//     FXGA にはないのかもしれない（SYSBOARD.H にだけ名前がある）。取り付ければ、その口が優先
//   - 取り付けのないデバイスの領域は取り付けなしとしてバスエラー、Reserved の領域は Reserved
//     としてバスエラーにする
//   - ビットストリング用の窓（A000_0000〜 がリード、B000_0000〜 がライト）は、デバイスの DR に当たる
//     （FXGABOAD.WRI 2.9。AR は、ソフトがあらかじめ設定する）。窓の中のアドレスは見ない。
//     HuC6272 だけは、アドレスの bit1 が1のとき DR の High。32ビットは16ビット2回（下位が先）。
//     ウェイトは16ビットごとにI/Oと同じ。8ビットアクセスは、16ビット幅のデバイスと同じレーンの扱い
//   - 窓の向きが逆のアクセス（リードの窓へのライト、ライトの窓へのリード）は Reserved 扱い。
//     2.9 の例は、書き込みの送り先に A400_0000 と書くが、表に従う（誤植と判断）
//   - 主メモリの取り付けサイズの外、末尾をまたぐアクセスは Reserved 扱い
//   - 拡張バスリセット、システム制御、SCU、PTC、拡張I/Oは16ビット幅とした（拡張バス上のデバイスと同じと推論）（割り込みコントローラ、タイマ、
//     K-PORT は VLIB.A が .h/.w で触るので確定。PIO は8ビット幅と資料にある）
//   - HuC6270 の AR への書き込みは、ISupArWatch（IOC の 7AR 保持）にも知らせる。書き込みのたびに、
//     デバイスに渡す前に呼ぶ（AR は バイト +0 の16ビット。ビットストリングの窓は DR だけなので対象外）
//   - システム制御の D00（REFMASK）、D40（IO_WAIT）、D80（KCS）、SCU（0720〜）、PTC（0730〜）は、
//     SYSBOARD.H にだけある。FXGA 資料にない。PIO の F800_0006 も資料にない（A2=A1=1）
//   - HuC6230、HuC6271 は書き込み専用（ライブラリに読み出しがない）。読むと0
//   - 8ビット幅のデバイスは、偶数アドレスのレジスタをD7-D0で読み書きする。16ビットのアクセスは1回の
//     アクセスで、上位バイトは捨てる（読み出しは0）。奇数アドレスの8ビットアクセスは、デバイスに届かない
//   - 16ビット幅のデバイスへの8ビット書き込みは、そのバイト側にだけ値が入り、反対側は0
//   - レジスタ表（sRegs...）にない、I/O空間のデバイスの中のアドレスは Reserved のバスエラー。
//     書き込み専用を読む、読み出し専用に書く、は、バスエラーにしない（0を返す、捨てる）
//   - HuC6273 のコマンドFIFOは、0050_0000、0050_0002 のどちらに書いても、FIFOへの書き込み。
//     読むとどちらもFIFOステータス（資料の表の読み方。CAUTION）
//   - HuC6272 のAR（資料は +0 のLow、+2 のHigh）は、Highへの書き込みの扱いが資料にない。デバイスに渡す
//   - 待ちサイクルは、ROM 2、DRAM 0、I/O 4（拡張I/Oは2）の固定。DRAM のページミス（3ウェイト）と
//     I/O のライトバッファはモデル化していない
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_BUS_CORE_H__
#define	__C62EMU_BUS_CORE_H__

#include <vector>
#include "common/types.h"
#include "interface/ibus.h"
#include "interface/iregport.h"
#include "interface/iardrport.h"
#include "interface/imemport.h"
#include "interface/isuparwatch.h"
#include "bus_map.h"
#include "bus_error.h"

namespace c62emu {
namespace bus {

// 領域の種類
enum BusTargetKind {
	BUSTGT_RESERVED = 0,	// メモリ空間の Reserved
	BUSTGT_DRAM,			// 主メモリ（取り付けたサイズの内か外かは、ここでは見ない）
	BUSTGT_ROM,				// ROM（設定してあるかどうかは、ここでは見ない）
	BUSTGT_IO,				// デバイス（I/O空間、I/Oイメージ経由、PIO）
	BUSTGT_IO_RESERVED,		// I/O空間の Reserved（I/Oイメージ経由も同じ）
	BUSTGT_WIN_READ,		// ビットストリング用の窓（リード側、A000_0000〜）
	BUSTGT_WIN_WRITE		// ビットストリング用の窓（ライト側、B000_0000〜）
};

// デバイス。I/O空間と、ビットストリング用の窓で使う
enum BusDevice {
	BUSDEV_NONE = 0,
	BUSDEV_KPORT,			// Kポート
	BUSDEV_C6230,
	BUSDEV_C6271,
	BUSDEV_C6261,
	BUSDEV_C6270A,			// HuC6270 #A
	BUSDEV_C6270B,			// HuC6270 #B
	BUSDEV_C6272,
	BUSDEV_EXT_RESET,		// 拡張バスリセット
	BUSDEV_SCU,				// シリアルコントローラ
	BUSDEV_PTC,				// PTC（カウンタ）
	BUSDEV_SYSTEM_CTRL,		// システム制御（内部）
	BUSDEV_INTERRUPT,		// 割り込みコントローラ（内部）
	BUSDEV_TIMER,			// タイマ（内部）
	BUSDEV_EXT_IO,			// 拡張I/O
	BUSDEV_C6273,			// HuC6273 のレジスタ
	BUSDEV_C6273_TBP,		// HuC6273 のテクスチャバッファ直接アクセス（パックモード、64Kバイト）
	BUSDEV_C6273_TBU,		// HuC6273 のテクスチャバッファ直接アクセス（アンパックモード、128Kバイト）
	BUSDEV_PIO,				// デバッガ・パラレルポート（メモリ空間だけ）
	BUSDEV_COUNT
};

// デバイスの口の種類。デバイスごとに決まっていて、attach() は合う口だけを受ける
enum BusPortKind {
	BUSPORT_REG = 0,		// レジスタ番号（IRegPort）
	BUSPORT_ARDR,			// AR（SR）とDR（IArDrPort）
	BUSPORT_MEM				// 領域（IMemPort）
};

// アドレス変換の結果
struct BUSTARGET {
	BusTargetKind	kind;
	BusDevice		device;		// IO、WIN_READ、WIN_WRITE のときだけ。ほかは BUSDEV_NONE
	u32				offset;		// 領域（デバイス）の先頭からのバイト数。
								// DRAM はアドレスそのもの、ROM は 1Mバイトのイメージの中の位置
};

// アクセスの種類（バスエラーの通知用）
enum BusAccess {
	BUSACC_READ = 0,		// メモリ空間の読み出し
	BUSACC_WRITE,			// メモリ空間の書き込み
	BUSACC_IN,				// IN命令
	BUSACC_OUT				// OUT命令
};

class Core : public IBus {
public:
	Core(u32 ramSize = BUS_RAM_DEFAULT);
	virtual ~Core();

	// メモリモード（0=2MB、1=4MB、2=8MB、3=16MB）で主メモリを作り直す（内容は0になる）。
	// 範囲外のモードは既定の2MBとして扱う。アプリ初期化時、reset前に呼ぶ想定
	void setMemoryMode(u32 mode);

	// デバイスの口を取り付ける。nullptr で外す。外れているデバイスの領域は取り付けなし。
	// デバイスの口の種類（BusPortKind）に合わない attach は、何もせず false を返す
	bool attachReg(BusDevice device, IRegPort *port);
	bool attachArDr(BusDevice device, IArDrPort *port);
	bool attachMem(BusDevice device, IMemPort *port);

	// ROMイメージを設定する（サイズは2のべき乗に切り上げて、足りない分は0xFFで埋める）
	void setRom(const u8 *data, u32 size);

	// バスエラー（範囲外アクセス）の通知先。nullptr なら通知しない（数えるだけ）
	void setErrorHandler(IBusErrorHandler *handler);

	// HuC6270 の AR への書き込みを知らせる先（IOC の 7AR 用）。nullptr なら知らせない。
	// 書き込みごとに、HuC6270 へ渡す前に呼ぶ（HuC6270 #0、#1 の AR（バイト +0）だけ）
	void setSupArWatch(ISupArWatch *watch);

	// 検出したバスエラーの数
	inline u32 errorCount() {
		return (mErrorCount);
	}

	// 主メモリの直接アクセス（ローダ、デバッガ用）
	inline u8 *ram() {
		return (mRam.data());
	}
	inline u32 ramSize() {
		return ((u32)mRam.size());
	}

	// IBus メモリ空間
	virtual u8 read8(u32 addr) override;
	virtual u16 read16(u32 addr) override;
	virtual u32 read32(u32 addr) override;
	virtual void write8(u32 addr, u8 data) override;
	virtual void write16(u32 addr, u16 data) override;
	virtual void write32(u32 addr, u32 data) override;

	// IBus I/O空間
	virtual u8 in8(u32 addr) override;
	virtual u16 in16(u32 addr) override;
	virtual u32 in32(u32 addr) override;
	virtual void out8(u32 addr, u8 data) override;
	virtual void out16(u32 addr, u16 data) override;
	virtual void out32(u32 addr, u32 data) override;

	// IBus 待ちサイクル
	virtual u32 waitCycles() override;

private:
	u32 RamSizeFromMode(u32 mode);
	void DecodeMem(u32 addr, BUSTARGET *out);
	void DecodeIo(u32 addr, BUSTARGET *out);
	bool IsRamRange(u32 offset, u32 width);
	u32 ReadMem(u32 addr, u32 width);
	void WriteMem(u32 addr, u32 data, u32 width);
	u32 ReadIo(u32 addr, u32 width);
	void WriteIo(u32 addr, u32 data, u32 width);
	u32 ReadRom(u32 offset, u32 width);
	bool FindReg(BusDevice device, u32 offset, bool isWrite, s32 *no);
	u32 WinOffset(BusDevice device, u32 addr);
	u32 WinRead(BusDevice device, u32 addr, u32 width);
	void WinWrite(BusDevice device, u32 addr, u32 data, u32 width);
	bool IsAttached(BusDevice device);
	bool IsPortSet(BusDevice device);
	u32 IoRead(BusDevice device, u32 offset, u32 width, BusAccess access, u32 addr);
	void IoWrite(BusDevice device, u32 offset, u32 data, u32 width, BusAccess access, u32 addr);
	u32 IoReadHalf(BusDevice device, u32 offset, u32 width, bool *reserved);
	void IoWriteHalf(BusDevice device, u32 offset, u32 data, u32 width, bool *reserved);
	u32 DeviceRead(BusDevice device, u32 offset, bool *reserved);
	void DeviceWrite(BusDevice device, u32 offset, u16 data, bool *reserved);
	void AddIoWait(BusDevice device, u32 count);
	void Unattached(const BUSTARGET *target, BusAccess access, u32 addr, u32 width, u32 data);
	void Error(BusErrorReason reason, BusAccess access, u32 addr, u32 width, u32 data);

	std::vector<u8>	mRam;
	std::vector<u8>	mRom;
	u32	mRomMask;
	IBusErrorHandler	*mHandler;
	ISupArWatch	*mSupArWatch;
	u32	mErrorCount;
	u32	mWait;
	IRegPort	*mReg[BUSDEV_COUNT];
	IArDrPort	*mArDr[BUSDEV_COUNT];
	IMemPort	*mMem[BUSDEV_COUNT];
};

}	// bus
}	// c62emu

#endif	// __C62EMU_BUS_CORE_H__
