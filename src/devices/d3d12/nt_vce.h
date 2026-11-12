//--------------------------------------------------------------------------------------------------
// File		: nt_vce.h
// Desc		: New鉄観音 シェーダーグルー 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_NT_VCE_H__
#define	__C62EMU_NT_VCE_H__

#include "common/types.h"
#include "interface/ivce.h"
#include "render/d3d12/d3d12_graphics.h"
#include "render/d3d12/computebuffer.h"
#include "render/d3d12/videoout_source.h"
#include "render/d3d12/compute_videoout.h"

// 解像度 
#define	NTVCE_HORIZONTAL_RESO	(256)
#define	NTVCE_VERTICAL_RESO		(240)

namespace c62emu {

class NtVce : public VideoOutSource, public IVce {
public:
	NtVce(GraphicsContext *gfxContext);
	virtual ~NtVce();
	
	s32 init(ID3D12Device *dev);
	s32 shutdown();

	// VideoOutSource
	virtual s32 dispatch() override;
	virtual Texture2D *texture() override;

	// IVce
	virtual void output() override;
	virtual void latchRaster(s32 raster, u16 *vceRegs, u16 *plttRAM) override;
	virtual void latchScreen(u16 CR, u16 oddEven) override;
	virtual void attachVideoDevice(
		IVdcSelector *vdc,
		IKingRasterizer *king,
		IRainRasterizer *rainbow) override;

private:
	s32 InitAdditionalBuffers(ID3D12Device *dev);

	// VCE 
	class Vce : public ComputeVideoOut {
	public:
		Vce(
			GraphicsContext *gfxContext,
			ComputeBuffer *plttRAM,
			ComputeBuffer *virtualScreen,
			ComputeBuffer *regsPerRaster);
		virtual ~Vce();

		inline void setVdc(ComputeBuffer *buff) {
			mPixelVdc = buff;
		}
		inline void setKing(ComputeBuffer *buff) {
			mPixelKing = buff;
		}
		inline void setRainbow(ComputeBuffer *buff) {
			mPixelRainbow = buff;
		}

	protected:
		virtual void BuildAdditionalTables(RootSignature *rootSig) override;
		virtual void BindAdditionalResources(ID3D12GraphicsCommandList *list) override;
	private:
		ComputeBuffer	*mPixelVdc;
		ComputeBuffer	*mPixelKing;
		ComputeBuffer	*mPixelRainbow;
		ComputeBuffer	*mPlttRAM;
		ComputeBuffer	*mVirtualScreen;
		ComputeBuffer	*mRegsPerRaster;
	};

	GraphicsContext	*mGfxContext;
	ComputeVideoOut	*mCompute;
	ComputeBuffer	*mPlttRAM;
	ComputeBuffer	*mVirtualScreen;
	ComputeBuffer	*mRegsPerRaster;
	ComputeBuffer	*mDummyBuffer;

	// メインメモリ側のテンポラリ 
	u32	mRegSnap[NTVCE_VERTICAL_RESO * 0x16];
	u32	mPlttSnap[NTVCE_VERTICAL_RESO * 512];
};

// アクセス関数 
NtVce *CreateNtVce(D3D12Graphics *gfx);
VideoOutSource *AsVideoOutSource(NtVce *vce);

}	// c62emu

#endif	// __C62EMU_NT_VCE_H__
		
