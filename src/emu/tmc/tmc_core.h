//--------------------------------------------------------------------------------------------------
// File		: tmc_core.h
// Desc		: タイマ制御部（TMC）
//			: 16ビットのダウンカウンタ。TCE が1の間、システムクロックの1/30でカウントする。
//			: ボローで TIREQ を立て、カウンタを TMR から読み直して続ける。
//			: 割り込み出力（INTTM）は、TIEN、TCE、TIREQ が全部1のときだけ出る
//
// 【資料にない、または推測で決めた点（CAUTION の一覧）】
//   - カウント数は TMR の値と等しい（TMR=FFFF で65535カウント）。DWC は TMR から1までを数え、
//     次のカウントでボロー（TIREQ セット、DWC に TMR を読み直す）として扱う
//   - TMR=0 は書き込み禁止だが、書けるものとして扱う。資料は「即時ボローが発生する」とだけ書く。
//     ここでは、TMR が0または1のとき、毎カウントでボローする（割り込みが止まらなくなる。実機でも止まる）。
//     この場合の DWC の値は、読み直した TMR のまま（0 のとき 0）
//   - TCE を 1→0 にしても DWC はそのまま残る（クリアしない）
//   - TCE が 0→1 のとき DWC に TMR を読み込む。すでに1のときに TCR を書いても読み込まない
//   - カウント中に TMR を書いても、DWC には反映しない。次のボローで読み直すときに使う
//   - 1/30 の分周は、TCE に関わらず常に動いている（TCE を立てたときに位相は戻さない）
//   - DWC の読み出しは、現在値そのもの（資料の「-1カウント」のずれは作らない）
//   - DWC は読み出し専用。書いても何も起きない。TCR の D15〜D3 は、書いても読むと0
//   - TCR で TIREQ を書き換える操作と、ボローが同時に起きたときの優先は決めない（同時には起きない）
//   - TMR、TCR は16ビットレジスタとして扱う（32ビットのアクセスはバスが16ビット2回に分ける）
//   - リセットでは、TCR=0、TMR=DWC=FFFF とする
//   - 時間の精度は、onClock に渡されるサイクルの粒度に従う
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_TMC_CORE_H__
#define	__C62EMU_TMC_CORE_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/iclock.h"
#include "interface/iregport.h"
#include "interface/iirqline.h"
#include "tmc_reg.h"

namespace c62emu {
namespace tmc {

class Core : public IDevice, public IClock, public IRegPort {
public:
	Core();
	virtual ~Core();

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// IClock。システムクロック（42.95454MHz）のサイクル数を渡す
	virtual void onClock(u32 cycles) override;

	// IRegPort
	virtual u16 readReg(u32 no) override;
	virtual void writeReg(u32 no, u16 data) override;

	// 割り込み要求線（INTTM）。割り込みコントローラの INTTM（ITC_LINE_TIMER）に当たる。
	// つなぐ先は知らない。nullptr で外す。出力は TIEN、TCE、TIREQ が全部1のとき真 
	void setIrqLine(IIrqLine *irq);

private:
	bool isIrqAsserted();
	void UpdateIrq();
	void Count(u32 ticks);
	void Borrow();

	u32			mTcr;		// TCR
	u32			mTmr;		// TMR
	u32			mDwc;		// DWC
	u32			mDiv;		// 1/30 分周の端数（システムクロックのサイクル数）
	IIrqLine	*mIrq;
	bool		mIrqOut;	// 要求線に出している状態
};

}	// tmc
}	// c62emu

#endif	// __C62EMU_TMC_CORE_H__
