//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_4.h
// Desc		: AURORA コマンド Line list
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDOP_4_H__
#define	__C62EMU_C6273_CMDOP_4_H__

#include "common/types.h"
#include "interface/icmddispatcher.h"
#include "c6273_cmdop.h"

namespace c62emu {
namespace c6273 {

class CmdOp4 : public CmdOp {
public:
	CmdOp4(ICmdDispatcher *te);
	virtual ~CmdOp4();

	// ICmdOp
	virtual s32 exec(u16 word) override;

private:
	ICmdDispatcher	*mTE;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDOP_4_H__

