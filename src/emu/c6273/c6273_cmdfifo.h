//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdfifo.h
// Desc		: AURORA コマンドFIFO 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMD_FIFO_H__
#define	__C62EMU_C6273_CMD_FIFO_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "c6273_reg.h"

// FIFOの深さ（最大は256段。PC-FXGAは32段だったのでそれに合わせる） 
#define	C6273_CMDFIFO_DEPTH		(32)


namespace c62emu {
namespace c6273 {

class CmdFifo : public IDevice {
public:
	CmdFifo(Register *r);
	virtual ~CmdFifo();

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// FIFO portへのアクセス 
	bool push(u16 data);
	bool pop(u16 *data);

	inline bool isEmpty() {
		return (mCount == 0);
	}
	inline bool isFull() {
		return (mCount == C6273_CMDFIFO_DEPTH);
	}

private:
	Register	*mReg;

	// FIFO 
	u16	mBuffer[C6273_CMDFIFO_DEPTH];
	u32	mHead;
	u32	mTail;
	u32	mCount;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMD_FIFO_H__

