//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_0.h
// Desc		: AURORA コマンド NOP
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDOP_0_H__
#define	__C62EMU_C6273_CMDOP_0_H__

#include "common/types.h"
#include "c6273_cmdop.h"

namespace c62emu {
namespace c6273 {

class CmdOp0 : public CmdOp {
public:
	CmdOp0() { }
	virtual ~CmdOp0() { }

	// ICmdOp
	virtual s32 exec(u16 word) override {
		(void)word;
		return (C62EMU_CMD_OP_STAT_COMPLETE);
	}
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDOP_0_H__

