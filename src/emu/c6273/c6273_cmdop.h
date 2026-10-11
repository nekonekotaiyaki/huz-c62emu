//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop.h
// Desc		: AURORA コマンド派生クラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDOP_H__
#define	__C62EMU_C6273_CMDOP_H__

#include "common/types.h"
#include "interface/icmdop.h"

namespace c62emu {
namespace c6273 {

class CmdOp : public ICmdOp {
public:
	CmdOp() {
		mHeader = 0;
		mWordCounter = 0;
		mGroupCounter = 0;
	}
	virtual ~CmdOp() { }

	virtual s32 setHeader(u16 word) override {
		mHeader = word;
		mWordCounter = 0;
		mGroupCounter = 0;
		return (C62EMU_CMD_OP_STAT_CONTINUE);
	}

protected:
	u16	mHeader;
	u8	mWordCounter;
	u8	mGroupCounter;
};


}	// c6273
}	//c62emu

#endif	// __C62EMU_C6273_CMDOP_H__

