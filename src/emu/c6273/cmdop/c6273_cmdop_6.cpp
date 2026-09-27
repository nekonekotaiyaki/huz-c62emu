//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_6.cpp
// Desc		: AURORA コマンド Put image
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdop_6.h"

namespace c62emu {
namespace c6273 {

CmdOp6::CmdOp6(ICmdDispatcher *pe)
{
	// 破棄しちゃダメ 
	mPE = pe;
}
CmdOp6::~CmdOp6()
{
}
s32 CmdOp6::exec(u16 word)
{
	(void)word;
	return (C62EMU_CMD_OP_STAT_COMPLETE);
}

}	// c6273
}	// c62emu

