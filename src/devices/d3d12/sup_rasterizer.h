//--------------------------------------------------------------------------------------------------
// File		: sup_rasterizer.h
// Desc		: 7up シェーダーグルー 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SUP_RASTERIZER_H__
#define	__C62EMU_SUP_RASTERIZER_H__

#include "common/types.h"
#include "interface/isuprasterizer.h"
#include "render/d3d12/d3d12_graphics.h"
#include "render/d3d12/computebuffer.h"
#include "videotransfer.h"
#include <vector>

// 解像度。VCEのPixelVdcと同じにする 
#define	SUP_HORIZONTAL_RESO	(256)
#define	SUP_VERTICAL_RESO	(240)

namespace c62emu {

class SupRasterizer : public ISupRasterizer {
public:

	SupRasterizer(GraphicsContext *gfxContext);
	virtual ~SupRasterizer();
	
	s32 init(ID3D12Device *dev);
	s32 shutdown();

	// IRasterizer
	virtual s32 dispatch() override;

	inline ComputeBuffer *buffer() {
		return (mDots);
	}

private:
	s32 InitBuffers(ID3D12Device *dev);

	// ラスタライザコンピュート本体 
	class Rasterizer : public VideoTransfer {
	public:
		Rasterizer(GraphicsContext *gfxContext, ComputeBuffer *dots);
		virtual ~Rasterizer();
	protected:
		virtual void BuildTables(RootSignature *rootSig) override;
		virtual void BindResources(ID3D12GraphicsCommandList *list) override;
		virtual void BarrierResources(CommandContext *cmd) override;
	private:
		ComputeBuffer	*mDots;
	};

	GraphicsContext	*mGfxContext;
	Rasterizer		*mCompute;
	ComputeBuffer	*mDots;
};

// アクセス関数 
SupRasterizer *CreateSupRasterizer(D3D12Graphics *gfx);
ISupRasterizer *AsISupRasterizer(SupRasterizer *rasterizer);

}	// c62emu

#endif	// __C62EMU_SUP_RASTERIZER_H__
		
