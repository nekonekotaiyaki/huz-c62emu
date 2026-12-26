//--------------------------------------------------------------------------------------------------
// File		: c6272_ks.h
// Desc		: KING KS転送 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6272_KS_H__
#define	__C62EMU_C6272_KS_H__

#include "common/types.h"
#include "interface/ikbus.h"
#include "interface/ikbusreceiver.h"
#include "c6272_reg.h"

#define	KS_KBUSSIG_SHIFT_CH1	(16)		// チャンネル1側のビットシフト量 
 
namespace c62emu {
namespace c6272 {

class Kbus;
class KS : public IKbus {
public:
	KS(Register *r, Kbus *bus, IKbusReceiver *rcv);
	virtual ~KS();
	void tick();
	void onWriteMode(u16 mode);

	// IKbus
	virtual u32 fetch() override;
	virtual u32 signal() override;

private:
	void TickChannel(s32 chan);

	Register		*mReg;
	Kbus			*mBus;
	IKbusReceiver	*mRcv;
	u32		mCurrentAddr[2];	// リードポインタ 
	u32		mDivCount[2];		// チャンネルごとの転送間隔カウンタ 
	bool	mPrevReadEn[2];		// 直近のtickまたは書き込みでのREAD EN状態 
	u32		mLastSignal;		// 直近tickで確定したKBusの制御線 
	u16		mLastData[2];		// 直近tickで読み出したデータ 
};

}	// c6272
}	// c62emu

#endif	// __C62EMU_C6272_KS_H__

