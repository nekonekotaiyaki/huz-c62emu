//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_2.cpp
// Desc		: AURORA コマンド Triangle list
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdop_2.h"

namespace c62emu {
namespace c6273 {

CmdOp2::CmdOp2(ICmdDispatcher *te)
{
	// 破棄しちゃダメ 
	mTE = te;
}
CmdOp2::~CmdOp2()
{
}
s32 CmdOp2::exec(u16 word)
{
	(void)word;
	return (C62EMU_CMD_OP_STAT_COMPLETE);
}

}	// c6273
}	// c62emu

