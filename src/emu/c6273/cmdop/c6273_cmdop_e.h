//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_e.h
// Desc		: AURORA コマンド Write LUT
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDOP_E_H__
#define	__C62EMU_C6273_CMDOP_E_H__

#include "common/types.h"
#include "interface/icmddispatcher.h"
#include "c6273_cmdop.h"

namespace c62emu {
namespace c6273 {

class CmdOpE : public CmdOp {
public:
	CmdOpE(ICmdDispatcher *o);
	virtual ~CmdOpE(); 

	// ICmdOp
	virtual s32 exec(u16 word) override;

private:
	ICmdDispatcher	*mOverlay;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDOP_E_H__

