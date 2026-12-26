//--------------------------------------------------------------------------------------------------
// File		: c6273_TE.h
// Desc		: AURORA コマンドバスデバイス（Transform & lighting Engine） 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_TE_H__
#define	__C62EMU_C6273_TE_H__

#include "common/types.h"
#include "c6273_icmdbus.h"
#include "c6273_icmdbusdevice.h"
#include "c6273_icmddispatcher.h"
#include "interface/iaurrasterizer.h"
#include "c6273_ipixeltiming.h"
#include "c6273_cmdproc.h"
#include "c6273_pixelfifo.h"
#include "c6273_TE_reg.h"
#include "c6273_TE_cop_mtx.h"
#include "c6273_TE_cop_light.h"
#include "c6273_TE_clip.h"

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
	TE(
		ICmdBus *bus,
		CmdProcessor *cmdProcessor,
		IAurRasterizer *r,
		PixelFifo *pixelFifo);
	virtual ~TE();

	// ZクリップがPE I-C mask registerを読む 
	void attachPE(IPEBus *pe);

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// ICmdBusDevice
	virtual s32 onPacket(u16 data) override;
	virtual bool isBlocked(u32 opcode, u32 option) override { return (false); }

	// ICmdDispatcher
	virtual void pushStripV(u16 *cmd, u8 index) override;
	virtual void pushStripVG(u16 *cmd, u8 index) override;
	virtual void pushStripVF(u16 *cmd, u8 index) override;
	virtual void pushStripT(u16 *cmd, u8 index) override;
	virtual void pushStripTG(u16 *cmd, u8 index) override;
	virtual void pushStripTF(u16 *cmd, u8 index) override;
	virtual void pushStripD(u16 *cmd, u8 index) override;
	virtual void pushStripDG(u16 *cmd, u8 index) override;
	virtual void pushStripDF(u16 *cmd, u8 index) override;
	virtual void pushTriangleV(u16 *cmd) override;	
	virtual void pushTriangleVG(u16 *cmd) override;
	virtual void pushTriangleVF(u16 *cmd) override;
	virtual void pushTriangleT(u16 *cmd) override;
	virtual void pushTriangleTG(u16 *cmd) override;
	virtual void pushTriangleTF(u16 *cmd) override;
	virtual void pushTriangleD(u16 *cmd) override;
	virtual void pushTriangleDG(u16 *cmd) override;
	virtual void pushTriangleDF(u16 *cmd) override;
	virtual void pushPolyline(u8 option, u16 *cmd, u8 index) override;
	virtual void pushLine(u8 option, u16 *cmd) override;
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
	virtual void writeLut(u8 index, u16 data) override { }
	virtual void readLut(u8 index) override { }

private:
	void TransformV(IAurRasterizer::VERTEX *out, const u16 *p);
	void TransformD(IAurRasterizer::VERTEX *out, const u16 *p);
	void TransformT(IAurRasterizer::VERTEX *out, const u16 *p);
	u16 LightFactor(const u16 *normal, bool *backFacing = nullptr);
	void PushStrip(const IAurRasterizer::VERTEX *curr, u8 index, bool facetColor);
	void PushPolyline(const IAurRasterizer::VERTEX *curr, u8 index, bool facetColor, bool hasNormal, bool back);
	bool LineCulled(bool hasNormal, bool back0, bool back1);
	u32 KickTriangle(const IAurRasterizer::VERTEX v[3]);
	u32 KickLine(const IAurRasterizer::VERTEX v[2], bool culled);

	ICmdBus			*mBus;
	IAurRasterizer	*mRasterizer;
	CmdProcessor	*mCmdProcessor;
	PixelFifo		*mPixelFifo;
	TERegister		*mReg;
	TECopCore		*mCore;
	TECopMtx		*mCop;
	TECopLight		*mLight;
	TEClip			*mClip;

	// トライアングルストリップのキャッシュ 
	IAurRasterizer::VERTEX	mStrip[2];

	// ポリラインの、直前の頂点。backは、その頂点の法線がビュー座標系で裏向き（Zが負）か 
	IAurRasterizer::VERTEX	mPolyPrev;
	bool	mPolyBack;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_TE_H__

