//--------------------------------------------------------------------------------------------------
// File		: c6261_core.h
// Desc		: New鉄 コア 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6261_CORE_H__
#define	__C62EMU_C6261_CORE_H__

#include "emu/device_test.h"
#include "common/types.h"
#include "interface/iclock.h"
#include "interface/idevice.h"
#include "interface/iardrport.h"
#include "interface/ivideodevice.h"
#include "interface/ivdcselector.h"
#include "interface/ivce.h"
#include "c6261_reg.h"
#include "c6261_pltt.h"
#include "c6261_vdcbussel.h"

namespace c62emu {
namespace c6261 {

// 【資料にない、または推測で決めた点（CAUTION の一覧）】
//   - CPW への書き込み、CPR からの読み出しのあと、CPA（パレットアドレス）を +1 する（9ビットでラップ）
//   - CPW を読むと、最後に書いた値を返す。CPR への書き込みは値を保持するだけ
//   - R00〜R15 以外のアドレスレジスタ（0x16〜0x1f）は、書き込み無視、読み出しは0
//   - ステータスレジスタを読んでも、ステータスは変化しない
class Core : public IDevice, public IArDrPort {
public:
	Core(
		IClock *cpu,
		IClock *tmc,
		IClock *psg,
		IVce *vce,
		IVdcSelector *vdcsel,
		IVideoDevice *supa,
		IVideoDevice *supb,
		IVideoDevice *aur,
		IVideoDevice *king);
	virtual ~Core();

	// IDevice
	virtual void reset() override;
	virtual void process() override;

	// IArDrPort（CPUバス）。16ビット幅なので part は 0 だけを使う。1（+2、+6）は何もしない 
	virtual u16 readSR(u32 part) override;
	virtual void writeAR(u32 part, u16 data) override;
	virtual u16 readDR(u32 part) override;
	virtual void writeDR(u32 part, u16 data) override;

private:
	void Interlace(bool shift1by2, bool use7MHz);
	void NonInterlace(bool line263, bool use7MHz);

	IClock			*mCpu;
	IClock			*mTmc;
	IClock			*mPsg;
	IClock			*mAurora;
	IVce			*mVce;
	IVideoDevice	*mKing;
	VdcBusSelector	*mVdcBusSel;
	Register		*mReg;
	Palette			*mPltt;

#if C62EMU_DEVICE_TEST
	// テストコード（c6261_core_test.cpp）
	void TestReset();
#endif
};


}	// c6261
}	// c62emu

#endif	// __C62EMU_C6261_CORE_H__
