//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdbus.h
// Desc		: AURORA 仮想コマンドバス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDBUS_H__
#define	__C62EMU_C6273_CMDBUS_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/icmdbus.h"
#include "c6273_cmdproc.h"
#include "c6273_reg.h"
#include "c6273_cmdfifo.h"
#include "c6273_TE.h"

namespace c62emu {
namespace c6273 {

class CmdBus : public IDevice, public ICmdBus {
public:
	CmdBus(Register *r, CmdFifo *fifo);
	virtual ~CmdBus();

	// IDevice
	virtual void reset() override;
	virtual void process() override;

	// ICmdBus
	virtual void onResult(u8 no, u16 data) override;
	virtual void onError() override;
	virtual void onIrqRequest(u16 kind) override;

private:
	ICmdBusDevice *RouteDevice(u32 opcode, u32 option);
	void HandleHeaderWord(u16 word);

	enum class State {
		Idle,	// 次のWORDをヘッダとして読む 
		Body,	// 本体をキックし続ける 
		Term,	// ターミネーションコードをチェックする 
		Hung,	// コマンドバスパニック状態 
	} mState;
	u32	mBodyCount;
	Register		*mReg;
	CmdFifo			*mFifo;
	CmdProcessor	*mCmdProcessor;
	ICmdBusDevice	*mCurrentDev;
	TE	*mTE;
	//PE	*mPE;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDBUS_H__

