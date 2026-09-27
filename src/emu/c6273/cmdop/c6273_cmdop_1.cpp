//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_1.cpp
// Desc		: AURORA コマンド Triangle strip
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdop_1.h"

namespace c62emu {
namespace c6273 {

CmdOp1::CmdOp1(ICmdDispatcher *te)
{
	// 破棄しちゃダメ 
	mTE = te;
}
CmdOp1::~CmdOp1()
{
}
s32 CmdOp1::exec(u16 word)
{
	(void)word;
	return (C62EMU_CMD_OP_STAT_COMPLETE);
}

}	// c6273
}	// c62emu

