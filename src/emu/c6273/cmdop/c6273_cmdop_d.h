//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_D.h
// Desc		: AURORA コマンド Read PE register
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDOP_D_H__
#define	__C62EMU_C6273_CMDOP_D_H__

#include "common/types.h"
#include "interface/icmddispatcher.h"
#include "c6273_cmdop.h"

namespace c62emu {
namespace c6273 {

class CmdOpD : public CmdOp {
public:
	CmdOpD(ICmdDispatcher *pe);
	virtual ~CmdOpD();

	// ICmdOp
	virtual s32 setHeader(u16 word) override;
	virtual s32 exec(u16 word) override;

private:
	ICmdDispatcher	*mPE;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDOP_D_H__

