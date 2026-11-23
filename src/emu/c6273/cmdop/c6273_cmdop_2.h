//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_2.h
// Desc		: AURORA コマンド Triangle list
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDOP_2_H__
#define	__C62EMU_C6273_CMDOP_2_H__

#include "common/types.h"
#include "interface/icmddispatcher.h"
#include "c6273_cmdop.h"

namespace c62emu {
namespace c6273 {

class CmdOp2 : public CmdOp {
public:
	CmdOp2(ICmdDispatcher *te);
	virtual ~CmdOp2();

	// ICmdOp
	virtual s32 setHeader(u16 word) override;
	virtual s32 exec(u16 word) override;

private:
	s32 Decode(u16 word);
	s32 DecodeTriangle(u8 option, u16 word);
	u32 TriangleWords(u8 option) const;

	ICmdDispatcher	*mTE;
	u16	mWordBuffer[256];
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDOP_2_H__

