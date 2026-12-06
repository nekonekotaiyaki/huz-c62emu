//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdbus.h
// Desc		: AURORA 仮想コマンドバス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDBUS_H__
#define	__C62EMU_C6273_CMDBUS_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/icmdbus.h"
#include "interface/iaurrasterizer.h"
#include "interface/iclockreceiver.h"
#include "c6273_cmdproc.h"
#include "c6273_reg.h"
#include "c6273_cmdfifo.h"
#include "c6273_pixelfifo.h"
#include "c6273_TE.h"
#include "c6273_PE.h"
#include "c6273_memctrl.h"

namespace c62emu {
namespace c6273 {

class CmdBus : public IDevice, public ICmdBus, public IClockReceiver {
public:
	CmdBus(
		Register *r,
		CmdFifo *cmdFifo,
		PixelFifo *pixelFifo,
		IAurRasterizer *rasterizer,
		MemoryController *memCtrl);
	virtual ~CmdBus();
	
	// SRST。ステートマシンとFIFOをクリアする。レジスタは変えない
	void restart();

	// IDevice
	virtual void reset() override;
	virtual void process() override;

	// ICmdBus
	virtual void onResult(u8 no, u16 data) override;
	virtual void onError() override;
	virtual void onIrqRequest(u16 kind) override;
	virtual void onCost(CmdCostKind kind, u32 clocks) override;

	// IClockReceiver
	virtual void onReceiveClock(u32 cycles) override;

	// Auto swap modeのFrame sync。TE・PEがアイドル状態になる。SRSTまで抜けない
	void onFrameSync();

	// MSTATのBusy用。課金された時間が、まだ経過していないか 
	// TE hold中も、TEはBusy（TE code control register: TEHLD、2.3.18.1）
	inline bool isTeBusy() {
		return ((mTeDebt > 0) || IsTeHeld());
	}
	inline bool isRzBusy() {
		return (mRzDebt > 0);
	}

private:
	bool IsTeHeld();
	ICmdBusDevice *RouteDevice(u32 opcode, u32 option);
	void DispatchWord(u16 word);
	void RunCommands();
	void PayDebt();
	void HandleHeaderWord(u16 word);
	void HandleTermination(u16 word);

	enum class State {
		Idle,	// 次のWORDをヘッダとして読む 
		Body,	// 本体をキックし続ける 
		Term,	// 終了コード 
		Hung,	// コマンドバスパニック状態 
	} mState;
	s32	mCycles;
	u32	mTeDebt;			// TEに課金された時間のうち、まだ経過していない分 
	u32	mRzDebt;			// ラスタライザに課金された時間のうち、まだ経過していない分 
	bool mFrameSyncIdle;	// Frame syncで入るアイドル状態（SRSTで抜ける）。TE、PEが止まる 
	Register		*mReg;
	CmdFifo			*mCmdFifo;
	PixelFifo		*mPixelFifo;
	CmdProcessor	*mCmdProcessor;
	ICmdBusDevice	*mCurrentDev;
	u32	mCurrentOpcode;
	u32	mCurrentOption;
	TE	*mTE;
	PE	*mPE;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDBUS_H__

