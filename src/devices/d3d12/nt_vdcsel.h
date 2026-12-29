//--------------------------------------------------------------------------------------------------
// File		: nt_vdcsel.h
// Desc		: New鉄観音 VDCセレクター シェーダーグルー 
//			: c6270A / c6270B / c6273 のバッファを集めて、VCEのPixelVdcに詰める 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_NT_VDCSEL_H__
#define	__C62EMU_NT_VDCSEL_H__

#include "common/types.h"
#include "interface/ivdcselector.h"
#include "render/d3d12/d3d12_graphics.h"
#include "render/d3d12/computebuffer.h"
#include "render/d3d12/constantbuffer.h"
#include "videotransfer.h"
#include "sup_rasterizer.h"
#include "aur_rasterizer.h"

// 解像度。VCEのPixelVdcと同じにする 
#define	NTVDCSEL_HORIZONTAL_RESO	(342)	// 7MHzのとき（341.33ドット）。5MHzでは、左の256だけを使う 
#define	NTVDCSEL_VERTICAL_RESO		(240)

namespace c62emu {

class NtVdcSelector : public IVdcSelector {
public:
	NtVdcSelector(GraphicsContext *gfxContext);
	virtual ~NtVdcSelector();
	
	s32 init(ID3D12Device *dev);
	s32 shutdown();

	// IVdcSelector
	virtual s32 dispatch(bool auroraSelected, bool use7MHz) override;

	// アタッチ 
	inline void attachSupA(SupRasterizer *r) {
		mSupA = r;
	}
	inline void attachSupB(SupRasterizer *r) {
		mSupB = r;
	}
	inline void attachAurora(AurRasterizer *r) {
		mAurora = r;
	}

	inline ComputeBuffer *pixelVdc() {
		return (mPixelVdc);
	}
	inline ComputeBuffer *pixelSupA() {
		return (mSupA ? mSupA->buffer() : mEmpty);
	}
	inline ComputeBuffer *pixelSupB() {
		return (mSupB ? mSupB->buffer() : mEmpty);
	}
	inline ComputeBuffer *pixelAur() {
		return (mAurora ? mAurora->dbuffBack() : mEmpty);
	}
	inline ConstantBuffer *control() {
		return (mControl);
	}

private:
	s32 InitBuffers(ID3D12Device *dev);
	ComputeBuffer *CreateU32Buffer(ID3D12Device *dev, const u32 dots);

	// コンピュート本体 
	class Selector : public VideoTransfer {
	public:
		Selector(GraphicsContext *gfxContext, NtVdcSelector *owner);
		virtual ~Selector();

	protected:
		virtual void BuildTables(RootSignature *rootSig) override;
		virtual void BindResources(ID3D12GraphicsCommandList *list) override;
		virtual void BarrierResources(CommandContext *cmd) override;

	private:
		NtVdcSelector	*mOwner;
		ConstantBuffer	*mControl;
	};

	GraphicsContext	*mGfxContext;
	Selector		*mCompute;

	// 外から参照  
	SupRasterizer	*mSupA;
	SupRasterizer	*mSupB;
	AurRasterizer	*mAurora;

	// 自分で作るもの 
	ComputeBuffer	*mPixelVdc;	// 書き込み先。VCEが読む 
	ComputeBuffer	*mEmpty;	// 入力がnullptrのときの代わり（全て0） 
	ConstantBuffer	*mControl;	// [0]=C6273が選べれているか、[1]=7MHzのドットクロックか 
};

// アクセス関数 
NtVdcSelector *CreateNtVdcSelector(D3D12Graphics *gfx);
IVdcSelector *AsIVdcSelector(NtVdcSelector *selector);

}	// c62emu

#endif	// __C62EMU_NT_VDCSEL_H__
		
