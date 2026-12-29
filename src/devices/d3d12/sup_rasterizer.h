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
#define	SUP_HORIZONTAL_RESO		(342)	// 7MHzのとき（341.33ドット）。5MHzでは、左の256だけを使う 
#define	SUP_VERTICAL_RESO		(240)

// ラインバッファサイズ 
// c6270_core.cppのバッファの定義と一致させている 
#define	SUP_SP_LINEBUFF_SIZE	(1024)
#define	SUP_BG_LINEBUFF_SIZE	(SUP_SP_LINEBUFF_SIZE >> 3)

namespace c62emu {

class SupRasterizer : public ISupRasterizer {
public:

	SupRasterizer(GraphicsContext *gfxContext);
	virtual ~SupRasterizer();
	
	s32 init(ID3D12Device *dev);
	s32 shutdown();

	// IRasterizer
	virtual s32 dispatch() override;

	// ISupRasterizer
	virtual void latchSpriteLine(s32 raster, const u16 *lineBuff) override;
	virtual void latchBgLine(s32 raster, const u32 *lineBuff) override;

	inline ComputeBuffer *buffer() {
		return (mDots);
	}
	inline ComputeBuffer *dots() {
		return (buffer());
	}
	inline ComputeBuffer *spLineBuffs() {
		return (mSpLineBuffs);
	}
	inline ComputeBuffer *bgLineBuffs() {
		return (mBgLineBuffs);
	}

private:
	s32 InitBuffers(ID3D12Device *dev);

	// ラスタライザコンピュート本体 
	class Rasterizer : public VideoTransfer {
	public:
		Rasterizer(GraphicsContext *gfxContext, SupRasterizer *owner);
		virtual ~Rasterizer();
	protected:
		virtual void BuildTables(RootSignature *rootSig) override;
		virtual void BindResources(ID3D12GraphicsCommandList *list) override;
		virtual void BarrierResources(CommandContext *cmd) override;
	private:
		ComputeBuffer	*mDots;
		ComputeBuffer	*mSpLineBuffs;
		ComputeBuffer	*mBgLineBuffs;
	};

	GraphicsContext	*mGfxContext;
	Rasterizer		*mCompute;
	ComputeBuffer	*mDots;
	ComputeBuffer	*mSpLineBuffs;
	ComputeBuffer	*mBgLineBuffs;

	u32	mLatchedSpLineBuff[SUP_VERTICAL_RESO][SUP_SP_LINEBUFF_SIZE];
	u32	mLatchedBgLineBuff[SUP_VERTICAL_RESO][SUP_BG_LINEBUFF_SIZE];
};

// アクセス関数 
SupRasterizer *CreateSupRasterizer(D3D12Graphics *gfx);
ISupRasterizer *AsISupRasterizer(SupRasterizer *rasterizer);

}	// c62emu

#endif	// __C62EMU_SUP_RASTERIZER_H__
		
