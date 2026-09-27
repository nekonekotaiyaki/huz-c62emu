//--------------------------------------------------------------------------------------------------
// File		: c6273_TE.h
// Desc		: AURORA コマンドバスデバイス（Transform & lighting Engine） 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_TE_H__
#define	__C62EMU_C6273_TE_H__

#include "common/types.h"
#include "interface/icmdbus.h"
#include "interface/icmdbusdevice.h"
#include "interface/icmddispatcher.h"
#include "c6273_cmdproc.h"
#include "c6273_TE_reg.h"
#include "c6273_TE_cop_mtx.h"

// CR
#define C6273_TE_CR_RJM				(1 << 9)	// Reject mode
#define C6273_TE_CR_MSH				(1 << 8)	// Mesh disable
#define C6273_TE_CR_TTST0			(0 << 6)	// TE test
#define C6273_TE_CR_TTST1			(1 << 6)	// TE test
#define C6273_TE_CR_TTST2			(2 << 6)	// TE test
#define C6273_TE_CR_TTST3			(3 << 6)	// TE test
#define C6273_TE_CR_LTEN			(1 << 5)	// Light Enable
#define C6273_TE_CR_SPEN			(1 << 4)	// Specular Enable
#define C6273_TE_CR_BCE				(1 << 2)	// Backface Cull Enable
#define C6273_TE_CR_NNF				(1 << 1)	// Negative Normal Flip
#define C6273_TE_CR_ICM				(1 << 0)	// I-C Mode


namespace c62emu {
namespace c6273 {

class TE : public ICmdBusDevice, public ICmdDispatcher {
public:
	TE(ICmdBus *bus, CmdProcessor *cmdProcessor);
	virtual ~TE();

	// IDevice
	virtual void reset() override;
	virtual void process() override;

	// ICmdBusDevice
	virtual void onPacket(u16 data) override;

	// ICmdDispatcher
	virtual void pushTriangle(s16 *vertices) override;
	virtual void pushLine(s16 *vertices) override;
	virtual void calcLight(s16 *normal) override;
	virtual void writeReg(u8 option, u16 *data) override;
	virtual void writeRegAddr(u16 addr, u16 data) override;
	virtual void readReg(u8 option) override;
	virtual void readRegAddr(u16 addr) override;
	virtual void matrixOp(u8 kind, s16 *m) override;
	virtual void matrixCopy(u8 kind) override;
	virtual void vertextest(s16 *vertices, u16 num) override;
	virtual void syncTE() override;	

	// PE only
	virtual void putImage(u8 kind, u16 *data, u16 size) override { }
	virtual void readPixel(u8 kind, u16 x, u16 y) override { }
	virtual void fillbuffer(u16 l, u16 t, u16 r, u16 b, u16 d, u16 z) override { }

private:
	ICmdBus	*mBus;
	CmdProcessor	*mCmdProcessor;
	TERegister	*mReg;
	TECopMtx	*mCop;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_TE_H__

