//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_9.h
// Desc		: AURORA コマンド Write PE register
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDOP_9_H__
#define	__C62EMU_C6273_CMDOP_9_H__

#include "common/types.h"
#include "interface/icmddispatcher.h"
#include "c6273_cmdop.h"

namespace c62emu {
namespace c6273 {

class CmdOp9 : public CmdOp {
public:
	CmdOp9(ICmdDispatcher *pe);
	virtual ~CmdOp9();

	// ICmdOp
	virtual s32 exec(u16 word) override;

private:
	ICmdDispatcher	*mPE;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDOP_9_H__

