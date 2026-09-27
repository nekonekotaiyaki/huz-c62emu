//--------------------------------------------------------------------------------------------------
// File		: cmdproc.h
// Desc		: AURORA コマンドプロセッサ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDPROC_H__
#define	__C62EMU_C6273_CMDPROC_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/icmdop.h"
#include <map>

namespace c62emu {
namespace c6273 {

class CmdProcessor : public IDevice {
public:
	CmdProcessor();
	virtual ~CmdProcessor();

	s32 fetch(u16 word);

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	inline void entry(u32 opcode, ICmdOp *op) {
		mCmdTable[opcode] = op;
	}

private:
	std::map<u32, ICmdOp*> mCmdTable;
	ICmdOp	*mCurrentOp;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDPROC_H__

