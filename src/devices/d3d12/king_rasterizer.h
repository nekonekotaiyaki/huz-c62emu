//--------------------------------------------------------------------------------------------------
// File		: king_rasterizer.h
// Desc		: KING シェーダーグルー 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_KING_RASTERIZER_H__
#define	__C62EMU_KING_RASTERIZER_H__

#include "common/types.h"
#include "interface/ikingrasterizer.h"
#include "interface/iframelistener.h"
#include "render/d3d12/d3d12_graphics.h"
#include "render/d3d12/computebuffer.h"
#include "videotransfer.h"

// 解像度。VCEのPixelKingと同じにする 
#define	KING_HORIZONTAL_RESO	(256)
#define	KING_VERTICAL_RESO		(240)


namespace c62emu {

class KingRasterizer : public IKingRasterizer {
public:
	KingRasterizer(GraphicsContext *gfxContext);
	virtual ~KingRasterizer();

	s32 init(ID3D12Device *dev);
	s32 shutdown();

	// IRasterizer
	virtual s32 dispatch() override;

	// IKingRasterizer
	virtual void latchBgLine(s32 raster, const BGLINE *line) override;

	// dispatch()（フレームの終わり）の通知先。破棄しない。
	// RAINBOW のように、自分でラスターを数えるが、フレームの先頭は知らないものが受け取る 
	inline void setFrameListener(IFrameListener *listener) {
		mFrameListener = listener;
	}

	inline ComputeBuffer *buffer() {
		return (mDots);
	}
	inline ComputeBuffer *pixelKing() {
		return (buffer());
	}
	inline ComputeBuffer *bgLineBuffs() {
		return (mBgLineBuffs);
	}

private:
	s32 InitBuffers(ID3D12Device *dev);

	// ラスタライザコンピュート本体 
	class Rasterizer : public VideoTransfer {
	public:
		Rasterizer(GraphicsContext *gfxContext, KingRasterizer *owner);
		virtual ~Rasterizer();
	protected:
		virtual void BuildTables(RootSignature *rootSig) override;
		virtual void BindResources(ID3D12GraphicsCommandList *list) override;
		virtual void BarrierResources(CommandContext *cmd) override;
	private:
		ComputeBuffer	*mDots;
		ComputeBuffer	*mBgLineBuffs;
	};

	GraphicsContext	*mGfxContext;
	IFrameListener	*mFrameListener;
	Rasterizer		*mCompute;
	ComputeBuffer	*mDots;
	ComputeBuffer	*mBgLineBuffs;

	IKingRasterizer::BGLINE	mLatchedBgLine[KING_VERTICAL_RESO];
};

// アクセス関数 
KingRasterizer *CreateKingRasterizer(D3D12Graphics *gfx);
IKingRasterizer *AsIKingRasterizer(KingRasterizer *rasterizer);

}	// c62emu

#endif	// __C62EMU_KING_RASTERIZER_H__
