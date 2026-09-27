//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_9.cpp
// Desc		: AURORA コマンド Write PE register
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdop_9.h"

namespace c62emu {
namespace c6273 {

CmdOp9::CmdOp9(ICmdDispatcher *pe)
{
	// 破棄しちゃダメ 
	mPE = pe;
}
CmdOp9::~CmdOp9()
{
}
s32 CmdOp9::exec(u16 word)
{
	(void)word;
	return (C62EMU_CMD_OP_STAT_COMPLETE);
}

}	// c6273
}	// c62emu


