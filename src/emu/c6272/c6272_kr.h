//--------------------------------------------------------------------------------------------------
// File		: c6272_kr.h
// Desc		: KING KR転送 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6272_KR_H__
#define	__C62EMU_C6272_KR_H__

#include "common/types.h"
#include "interface/ikbus.h"
#include "interface/ikbusreceiver.h"
#include "c6272_reg.h"

namespace c62emu {
namespace c6272 {

class Kbus;	// 循環インクルードを防ぐ 
class KR : public IKbus {
public:
	KR(Register *r, Kbus *bus, IKbusReceiver *rcv);
	virtual ~KR();
	void tick();

	// IKbus
	virtual u32 fetch() override;
	virtual u32 signal() override;

private:
	Register		*mReg;
	Kbus			*mBus;
	IKbusReceiver	*mRcv;
};

}	// c6272
}	// c62emu

#endif	// __C62EMU_C6272_KR_H__

