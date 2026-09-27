//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_4.cpp
// Desc		: AURORA コマンド Line list
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdop_4.h"

namespace c62emu {
namespace c6273 {

CmdOp4::CmdOp4(ICmdDispatcher *te)
{
	// 破棄しちゃダメ 
	mTE = te;
}
CmdOp4::~CmdOp4()
{
}
s32 CmdOp4::exec(u16 word)
{
	(void)word;
	return (C62EMU_CMD_OP_STAT_COMPLETE);
}

}	// c6273
}	// c62emu

