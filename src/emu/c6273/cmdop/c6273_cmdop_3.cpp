//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_3.cpp
// Desc		: AURORA コマンド Poly line
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdop_3.h"

namespace c62emu {
namespace c6273 {

CmdOp3::CmdOp3(ICmdDispatcher *te)
{
	// 破棄しちゃダメ 
	mTE = te;
}
CmdOp3::~CmdOp3()
{
}
s32 CmdOp3::exec(u16 word)
{
	(void)word;
	return (C62EMU_CMD_OP_STAT_COMPLETE);
}

}	// c6273
}	// c62emu

