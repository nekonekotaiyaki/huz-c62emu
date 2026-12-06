//--------------------------------------------------------------------------------------------------
// File		: c6273_PE.h
// Desc		: AURORA コマンドバスデバイス（Pixel Engine） 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_PE_H__
#define	__C62EMU_C6273_PE_H__

#include "common/types.h"
#include "interface/icmdbus.h"
#include "interface/icmdbusdevice.h"
#include "interface/icmddispatcher.h"
#include "interface/irasterizer.h"
#include "interface/ipixeltiming.h"
#include "interface/iclockreceiver.h"
#include "interface/iaurrasterizer.h"
#include "interface/ipebus.h"
#include "interface/ipebusreceiver.h"
#include "c6273_cmdproc.h"
#include "c6273_pixelfifo.h"
#include "c6273_PE_reg.h"


namespace c62emu {
namespace c6273 {

class PE :
	public ICmdBusDevice,
	public ICmdDispatcher,
	public IPixelTiming,
	public IClockReceiver,
	public IPEBus {
public:
	PE(ICmdBus *bus, CmdProcessor *cmdProcessor, IAurRasterizer *r, PixelFifo *pixelFifo);
	virtual ~PE();

	void onFrameSync(u16 dpctl);

	// IDevice
	virtual void reset() override;
	virtual void process() override;

	// ICmdBusDevice
	virtual s32 onPacket(u16 data) override;
	virtual bool isBlocked(u32 opcode, u32 option) override;

	// ICmdDispatcher
	virtual void putImage(u8 kind, u16 *data, u16 size) override;
	virtual void readPixel(u8 kind, u16 x, u16 y) override;
	virtual void fillbuffer(u16 l, u16 t, u16 r, u16 b, u16 d, u16 z) override;
	virtual void readReg(u8 option) override;
	virtual void readRegAddr(u16 addr) override { }
	virtual void writeReg(u8 option, u16 *data) override;
	virtual void writeRegAddr(u16 addr, u16 data) override { }
	virtual void writeLut(u8 index, u16 data) override;
	virtual void readLut(u8 index) override;
	virtual void pushPolyline(u8 option, u16 *cmd, u8 index) override { }
	virtual void pushLine(u8 option, u16 *cmd) override { }

	// IPixelTiming
	virtual u32 clocksPerPixel(bool textured) override;

	// IClockReceiver
	virtual void onReceiveClock(u32 cycles) override {
		mCycles += (s32)cycles;
	}

	// IPEBus
	virtual u16 clearZ() override;
	virtual u16 clearColor() override;
	virtual u16 control() override;
	virtual u16 icMask() override;
	virtual u16 flashIc() override;
	virtual u16 textureSelect() override;
	virtual u16 clearTexture() override;
	virtual u16 cwtXOffset() override;
	virtual u16 cwtYOffset() override;
	virtual u16 overlayLut(u32 index) override;
	virtual u16 packColor(u16 color, u16 icMask) override;
	virtual u16 unpackColor(u16 value, u16 icMask) override;
	virtual u16 clearMask() override;
	virtual u16 mask() override;
	virtual u16 target() override;
	virtual void consumeClocks(PEClockKind kind, u32 clocks) override;

	// TE only
	virtual void pushStripV(u16 *cmd, u8 index) override { }
	virtual void pushStripVG(u16 *cmd, u8 index) override { }
	virtual void pushStripVF(u16 *cmd, u8 index) override { }
	virtual void pushStripT(u16 *cmd, u8 index) override { }
	virtual void pushStripTG(u16 *cmd, u8 index) override { }
	virtual void pushStripTF(u16 *cmd, u8 index) override { }
	virtual void pushStripD(u16 *cmd, u8 index) override { }
	virtual void pushStripDG(u16 *cmd, u8 index) override { }
	virtual void pushStripDF(u16 *cmd, u8 index) override { }
	virtual void pushTriangleV(u16 *cmd) override { }
	virtual void pushTriangleVG(u16 *cmd) override { }
	virtual void pushTriangleVF(u16 *cmd) override { }
	virtual void pushTriangleT(u16 *cmd) override { }
	virtual void pushTriangleTG(u16 *cmd) override { }
	virtual void pushTriangleTF(u16 *cmd) override { }
	virtual void pushTriangleD(u16 *cmd) override { }
	virtual void pushTriangleDG(u16 *cmd) override { }
	virtual void pushTriangleDF(u16 *cmd) override { }
	virtual void matrixOp(u8 kind, s16 *m) override { }
	virtual void matrixCopy(u8 kind) override { }
	virtual void vertextest(s16 *vertices, u16 num) override { }
	virtual void syncTE() override { }

	inline void attachReceiver(IPEBusReceiver *r) {
		mReceiver = r;
	}

private:
	void PutImageToTBuf(u16 *data, u16 size);
	void ReadPixelFromTBuf(u16 x, u16 y);

	ICmdBus			*mBus;
	IAurRasterizer	*mRasterizer;
	CmdProcessor	*mCmdProcessor;
	PixelFifo		*mPixelFifo;
	IPEBusReceiver	*mReceiver;
	PERegister		*mReg;
	u16	mOverlayLut[4];		// Overlay LUT。[0]は常に0（透明）
	s32	mCycles;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_PE_H__

