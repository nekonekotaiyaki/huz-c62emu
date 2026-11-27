//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_6.h
// Desc		: AURORA コマンド Put image
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDOP_6_H__
#define	__C62EMU_C6273_CMDOP_6_H__

#include "common/types.h"
#include "interface/icmddispatcher.h"
#include "c6273_cmdop.h"

namespace c62emu {
namespace c6273 {

class CmdOp6 : public CmdOp {
public:
	CmdOp6(ICmdDispatcher *pe);
	virtual ~CmdOp6();

	// ICmdOp
	virtual s32 exec(u16 word) override;

private:
	ICmdDispatcher	*mPE;
	u16	mWordBuffer[256];
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDOP_6_H__

