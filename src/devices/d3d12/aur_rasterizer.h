//--------------------------------------------------------------------------------------------------
// File		: aur_rasterizer.h
// Desc		: Aurora シェーダーグルー 
//			: IAurRasterizerの窓口と、ビデオ出力（Frameのfrontを、ラスターごとにVCEへ転送）
//			: バッファへの描画は AurFrameProcess が行う 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_AUR_RASTERIZER_H__
#define	__C62EMU_AUR_RASTERIZER_H__

#include "common/types.h"
#include "interface/iaurrasterizer.h"
#include "render/d3d12/d3d12_graphics.h"
#include "render/d3d12/computebuffer.h"
#include "render/d3d12/constantbuffer.h"
#include "videotransfer.h"
#include "aur_frameprocess.h"

// 解像度 
#define	AUR_VCE_VERTICAL_RESO	(240)

namespace c62emu {

class AurRasterizer : public IAurRasterizer {
public:
	typedef AurFrameProcess::TRIANGLE	TRIANGLE;

	AurRasterizer(GraphicsContext *gfxContext);
	virtual ~AurRasterizer();
	
	s32 init(ID3D12Device *dev);
	s32 shutdown();

	// IRasterizer
	virtual s32 dispatch() override;

	// IAurRasterizer
	virtual u32 drawTriangle(
		const VERTEX v[3], const s16 *clip, const s16 *st, u16 cr, u16 meshPattern) override;
	virtual void swap(
		u16 dpctl,
		u16 peControl,
		u16 icMask,
		u16 clearZ,
		u16 clearColor,
		u16 clearMask,
		u16 frameControl,
		s32 shiftY) override;
	virtual void attachPE(IPEBus *pe) override;
	virtual void latchRaster(s32 line) override;

	s32 readBack(u32 *out);

	inline void swapDBuff() {
		mBack ^= 1;
	}

	// バッファを返す 
	inline ComputeBuffer *dbuff(s32 index) {
		return (mDBuff[index]);
	}
	inline ComputeBuffer *dbuffBack() {
		return (dbuff(mBack));
	}
	inline ComputeBuffer *dbuffFront() {
		return (dbuff(mBack ^ 1));
	}
	inline ConstantBuffer *control() {
		return (mCtl);
	}
	inline ComputeBuffer *framebuff0() {
		return (mFrame->buff(0));
	}
	inline ComputeBuffer *framebuff1() {
		return (mFrame->buff(1));
	}

private:

	// ラスタライザコンピュート本体（ビデオ出力）
	class Rasterizer : public VideoTransfer {
	public:
		Rasterizer(GraphicsContext *gfxContext, AurRasterizer *owner);
		virtual ~Rasterizer();
	protected:
		virtual void BuildTables(RootSignature *rootSig) override;
		virtual void BindResources(ID3D12GraphicsCommandList *list) override;
		virtual void BarrierResources(CommandContext *cmd) override;
	private:
		AurRasterizer	*mOwner;
	};

	// 定数バッファ 
	struct CONTROL {
		u32	front;
		u32	rowFirst;
		u32	rowEnd;
		u32	peControl;		// PE control register
		u32	icMask;			// PE I-C mask register
		s32	shiftY;
		u32	dpctl;			// Display control register
		u32	clearColor;		// PE clear color value register
		u32	clearMask;		// PE clear mask register
		u32	padding[3];
	};

	// swap()でラッチしたレジスタ。ビデオ出力に使う 
	// CAUTION: PE control、IC mask、Display control register（HCE）をいつ読むかは、マニュアルに記述がない。
	//			ここでは最後のswap()の値を、描画（Z比較）とビデオ出力に使う 
	struct FRAME {
		u16	dpctl;			// Display control register
		u16	peControl;		// PE control register
		u16	icMask;			// PE I-C mask register
		s32	shiftY;			// 垂直のずらし（EVB - VCE表示開始ラスター）
	};
	struct RASTER {
		u32	front;		// そのラスターで読むバッファ 
		u32	pos;		// そのラスターの時点までに積まれたPE_PROCESSの数 
		u32	dpctl;		// Display control register。HCE（Hidden clear）をVideo outが見る 
		u32	clearColor;	// PE clear color value register。Hidden clearの未描画の画素に使う 
		u32	clearMask;	// PE clear mask register 
	};

	s32 InitBuffers(ID3D12Device *dev);
	bool SetupTriangle(
		TRIANGLE *out,
		const IAurRasterizer::VERTEX v[3],
		const s16 *clip,
		const s16 *st,
		u16 cr);
	s32 TransferLines(const RASTER *r, u32 first, u32 end);
	void LatchSlot(RASTER *r, u32 pos);

	GraphicsContext	*mGfxContext;
	Rasterizer		*mCompute;
	AurFrameProcess	*mFrame;
	IPEBus			*mPE;
	ComputeBuffer	*mDBuff[2];	
	ConstantBuffer	*mCtl;
	u32	mBack;
	u32	mDropped;					// キュー満杯で捨てた三角形の数 
	FRAME	mFrameReg;
	RASTER	mRaster[AUR_VCE_VERTICAL_RESO];
};

// アクセス関数 
AurRasterizer *CreateAurRasterizer(D3D12Graphics *gfx);
IRasterizer *AsIRasterizer(AurRasterizer *rasterizer);

}	// c62emu

#endif	// __C62EMU_AUR_RASTERIZER_H__
		
