//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_D.cpp
// Desc		: AURORA コマンド Read PE register
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdop_d.h"

namespace c62emu {
namespace c6273 {

CmdOpD::CmdOpD(ICmdDispatcher *pe)
{
	// 破棄しちゃダメ 
	mPE = pe;
}
CmdOpD::~CmdOpD()
{
}
s32 CmdOpD::exec(u16 word)
{
	(void)word;
	return (C62EMU_CMD_OP_STAT_COMPLETE);
}

}	// c6273
}	// c62emu

