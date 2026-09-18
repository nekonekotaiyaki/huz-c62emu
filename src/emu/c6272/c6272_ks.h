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

// status()/fetch() のビット割り当て 
// bit 0-15  : チャンネル0(#1) 
// bit 16-31 : チャンネル1(#2) 
#define	KS_BUSSTAT_ACTIVE		(1 << 0)	// 転送中(READ EN)かどうか 
#define	KS_BUSSTAT_SHIFT_CH1	(16)		// チャンネル1側のビットシフト量 
 
namespace c62emu {
namespace c6272 {

class Kbus;
class KS : public IKbus {
public:
	KS(Register *r, Kbus *bus, IKbusReceiver *rcv);
	virtual ~KS();
	void tick();

	virtual u32 fetch() override;
	virtual u32 status() override;

private:
	void TickChannel(s32 chan);

	Register		*mReg;
	Kbus			*mBus;
	IKbusReceiver	*mRcv;
	u32		mCurrentAddr[2];	// リードポインタ 
	bool	mPrevReadEn[2];		// 直近tickでのREAD EN状態 
	u32		mLastStatus;		// 直近tickで確定したstatus 
	u16		mLastData[2];		// 直近tickで読み出したデータ 
};

}	// c6272
}	// c62emu

#endif	// __C62EMU_C6272_KS_H__

