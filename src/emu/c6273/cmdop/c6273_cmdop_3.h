//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_3.h
// Desc		: AURORA コマンド Poly line
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDOP_3_H__
#define	__C62EMU_C6273_CMDOP_3_H__

#include "common/types.h"
#include "interface/icmddispatcher.h"
#include "c6273_cmdop.h"

namespace c62emu {
namespace c6273 {

class CmdOp3 : public CmdOp {
public:
	CmdOp3(ICmdDispatcher *te);
	virtual ~CmdOp3();

	// ICmdOp
	virtual s32 exec(u16 word) override;

private:
	ICmdDispatcher	*mTE;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDOP_3_H__

