//--------------------------------------------------------------------------------------------------
// File		: c6272_core.h
// Desc		: KING コア 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6272_CORE_H__
#define	__C62EMU_C6272_CORE_H__

#include "emu/device_test.h"
#include "common/types.h"
#include "interface/ivideodevice.h"
#include "interface/iardrport.h"
#include "interface/iirqline.h"
#include "interface/ikbusreceiver.h"
#include "interface/iscsitarget.h"
#include "interface/ikingrasterizer.h"
#include "c6272_reg.h"
#include "c6272_kbus.h"
#include "c6272_bg.h"

namespace c62emu {
namespace c6272 {

class Core : public IVideoDevice, public IArDrPort {
public:
	Core(IKingRasterizer *r, IKbusReceiver *kr, IKbusReceiver *ks);

	virtual ~Core();

	// 割り込み要求線（INT）。割り込みコントローラの INT72 に当たる。つなぐ先は知らない。nullptr で外す。
	//
	// 割り込み出力は、SR の割り込みステータス（D14-D10）のどれかが立っていること。レジスタは割り込みを知らない。
	// ブロック別コントロールレジスタの許可ビットで許可された原因が発生したときだけ、対応するビットが立つ
	// （資料: 許可された割り込み原因が発生すると、ステータスレジスタの対応するビットがセットされ、割り込みがアクティブになる）。
	// ステータスのクリアの条件は、割り込みごとに違う（資料の「割り込みステータス」の記述）:
	//   SCSIBK  : REG.07（SCSIリセットインタラプト）をリードするとクリア（Scsi が持つ）
	//   SCDMA   : REG.0B（SCSI DMA有効）をリードするとクリア（Scsi が持つ）
	//   SBCODE  : SR のサブコード（D31-D24）、または REG.08（サブコードデータ）をリードするとクリア
	//   RASTER  : REG.40 の RINT（D1）をリセットして、そのあと SR をリードするとクリア
	//   SOUND   : HuC6230 ステータス（REG.53）をリードするとクリア
	// RASTER は、REG.40 の RINT が1のとき、ラスターカウンタが REG.44 に書いた値になったところで立つ。
	// REG.44 は書き込み専用で、即有効（D8-D0 がラスター番号。0〜261）。
	// CAUTION: カウンタが同じ値の間に RINT を立てたり、REG.44 を書いたりしても、立たない（次のフレームで立つ）とした
	// BUSY（D9）は割り込みを出さない。
	// CAUTION: REG.53 を読んだとき、REG.53（KS_STAT）のビット自体が下りるかは資料にない。ビットも下ろすことにした。
	// 根拠は、SDK の ADPCM ライブラリの動き。再生のたびに REG.53 を読み、ENDのビットが立っているチャンネルを停止中とみなす。
	// ビットが残っていると、再生中のもう片方のチャンネルまで止めてしまう
	void setIrqLine(IIrqLine *irq);

	// SCSI のコネクタ。ターゲット（CD-ROM ドライブなど）を挿す。ID が使用済みなら false 
	bool attachScsi(IScsiTarget *target);

	// IArDrPort
	// ARは Low だけを使う。High への書き込みは何もしない（CAUTION: 資料に動作の記述がない）
	virtual u16 readSR(u32 part) override;
	virtual void writeAR(u32 part, u16 data) override;
	virtual u16 readDR(u32 part) override;
	virtual void writeDR(u32 part, u16 data) override;

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// IVideoDevice
	virtual void onDotClock(u32 cycles) override;
	virtual void onHsync() override;
	virtual void onVsync() override;
	virtual void kickVideo() override;

private:
	void UpdateIrq();
	void SetRaster(u16 raster);
	void WriteRegL(u16 data);
	void WriteRegH(u16 data);
	u16 ReadRegL();
	u16 ReadRegH();

	// REG.00-0B のうち、このクラスが受け持つレジスタか。REG.08（サブコード）は含まない 
	inline bool IsScsiReg(u8 reg) {
		return ((reg <= C6272_REG_SCSI_DMACR) && (reg != C6272_REG_SCSI_SUBCTRL));
	}

	IKingRasterizer	*mRasterizer;
	IIrqLine	*mIrq;
	bool		mIrqOut;	// 今出している割り込み要求 
	Register	*mReg;
	Kbus		*mBus;
	Bg			*mBg;
	u32	mDot;

#if C62EMU_DEVICE_TEST
	// テストコード（c6272_core_test.cpp）
	void TestReset();
	void TestHsync();
	void TestVsync();
#endif
};

}	// c6272
}	// c62emu

#endif	// __C62EMU_C6272_CORE_H__
