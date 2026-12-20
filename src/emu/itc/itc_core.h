//--------------------------------------------------------------------------------------------------
// File		: itc_core.h
// Desc		: 割り込みコントローラ（ITC）
//			: 周辺チップの割り込み要求線とタイマの要求を、マスクとレベルを掛けて1本のINT（レベル付き）にまとめる。
//			: CPU のアドレスエラーは NMI の要因で、ISR に残す。NMI は IIrqLine に出す（つながり先は知らない）
//
// 【資料にない、または推測で決めた点（CAUTION の一覧）】
//   - ISR のビット位置は D7=AERR、D6=TM、D5=EX、D4=KP、D3=7A、D2=72、D1=7B、D0=73 とした
//     （GA資料の図は D6 を AERR と読めるが、IMR が D6〜D0 の7ビットで、ILR の並びと合うほうにした）
//   - 同じレベルが重複したときは、CPU に出すレベルが同じなので、どちらが先かは決めない（ソフトが判別する）
//   - IMR、ILR の上位ビットは、読むと0
//   - ILR のレベル値 0〜7（INT8〜INTF）は、CPU にそのまま 8 を足して渡す（V810 の INTV3〜0 = 8〜15）
//   - リセットでは、要求線の状態（デバイスの出力）は変えない。マスクとレベルとAERRだけ初期値にする
//   - 16ビットレジスタとして扱う（32ビットのアクセスはバスが16ビット2回に分ける）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ITC_CORE_H__
#define	__C62EMU_ITC_CORE_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/iregport.h"
#include "interface/iirqline.h"
#include "interface/icpu.h"
#include "itc_reg.h"

namespace c62emu {
namespace itc {

class Core : public IDevice, public IRegPort {
public:
	Core(ICpu *cpu);
	virtual ~Core();

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// IRegPort
	virtual u16 readReg(u32 no) override;
	virtual void writeReg(u32 no, u16 data) override;

	// デバイスにつなぐ要求線。デバイスは、これに setIrq() するだけ
	IIrqLine *irqLine(ItcLine line);

	// NMI の出力先。つながないと、NMI は出さない（確認用の状態だけ更新する）
	void setNmiLine(IIrqLine *line);

	// CPU が検出したアドレスエラー。ISR の D7 に立て、NMI を出す。IO_ADRERR_CLR を書くまで保持する
	void setAddressError();

	// 今 CPU に出している状態（確認用）
	inline bool isIntAsserted() {
		return (mOutInt);
	}
	inline u32 intLevel() {
		return (mOutLevel);
	}

private:
	// 要求線1本ぶん。デバイスからの setIrq を、コアに伝える
	class Line : public IIrqLine {
	public:
		Line(Core *core, ItcLine no) {
			mCore = core;
			mNo = no;
		}
		virtual ~Line() { }
		virtual void setIrq(bool asserted) override {
			mCore->SetRequest(mNo, asserted);
		}

	private:
		Core	*mCore;
		ItcLine	mNo;
	};

	void SetRequest(ItcLine line, bool asserted);
	bool CanChangeLevel();
	u16 ReadLevels(u32 reg);
	void WriteLevels(u32 reg, u16 data);
	void Update();

	ICpu	*mCpu;
	IIrqLine	*mNmiLine;
	Line	*mLine[ITC_LINE_COUNT];
	u32		mReq;		// 要求線の状態（ビット位置は ITC_LINE_*）
	u32		mMask;		// IMR（1で禁止）
	u32		mLevel[ITC_LINE_COUNT];	// 要求線ごとのレベル値（0〜7）
	bool	mAerr;		// アドレスエラー
	bool	mOutInt;	// CPU に出している INT
	u32		mOutLevel;	// CPU に出しているレベル値（0〜7）
	bool	mOutNmi;	// CPU に出している NMI
};

}	// itc
}	// c62emu

#endif	// __C62EMU_ITC_CORE_H__
