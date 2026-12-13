//--------------------------------------------------------------------------------------------------
// File		: rain_rasterizer.h
// Desc		: RAINBOW シェーダーグルー 
//
// c6271 が 16 ラスターごとに渡すブロック（逆量子化済み係数 / RLE トークン）と、ラスターごとの
// 出力情報を集めて、1 フレームぶんを 3 つのコンピュートで処理して PixelRainbow を作る。
//   1. RainDecode     : IDCT + 画素パック。DCT ブロックをスロットバッファの画素にする 
//   2. RainRle        : RLE ブロックをスロットバッファのパレットコードにする 
//   3. RainRasterizer : ラスターごとにスロットから読み、スクロール/フィルタ/透明を行う 
// スロットバッファはフレームをまたいで保持する（表示中のブロックが前のフレームでラッチされたものでも読める）。
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_RAIN_RASTERIZER_H__
#define	__C62EMU_RAIN_RASTERIZER_H__

#include "common/types.h"
#include "interface/irainrasterizer.h"
#include "interface/iframelistener.h"
#include "render/d3d12/d3d12_graphics.h"
#include "render/d3d12/computebuffer.h"
#include "videotransfer.h"
#include <vector>

// 解像度。VCEのPixelRainbowと同じにする 
#define	RAIN_HORIZONTAL_RESO	(256)
#define	RAIN_VERTICAL_RESO		(240)

// 1 フレームの間に保持できるブロック数（フレームごとに 262 / 16 = 17 ブロック程度）
#define	RAIN_MAX_PENDING		(32)
// 1 フレームのラスター数の上限 
#define	RAIN_MAX_RASTERS		(264)
// RLE トークンバッファ（uint 単位）。c6271 の C6271_RLE_BUFFER_SIZE / 4 
#define	RAIN_RLE_UINTS			(3072)

namespace c62emu {

class RainRasterizer : public IRainRasterizer, public IFrameListener {
public:
	RainRasterizer(GraphicsContext *gfxContext);
	virtual ~RainRasterizer();

	s32 init(ID3D12Device *dev);
	s32 shutdown();

	// IRasterizer
	// 1 フレームぶんの処理。外から呼ぶ必要はない（onFrameEnd から呼ばれる）
	virtual s32 dispatch() override;

	// IFrameListener
	// c6271 は VSYNC を知らず、latchRaster の回数でラスターを数える。
	// フレームの先頭（カウントのリセット）は、KING のフレーム終端の通知から得る 
	virtual void onFrameEnd() override;

	// IRainRasterizer
	virtual void latchBlock(s32 slot, const BLOCK *block) override;
	virtual void latchRaster(const RASTER *raster) override;

	inline ComputeBuffer *pixelRainbow() {
		return (mPixelRainbow);
	}

private:
	s32 InitBuffers(ID3D12Device *dev);
	ComputeBuffer *CreateBuffer(ID3D12Device *dev, u32 count);

	// 複数の UAV を u0.. に順に束ねるだけのコンピュートパス 
	class Pass : public VideoTransfer {
	public:
		Pass(GraphicsContext *gfxContext, const std::vector<ComputeBuffer*> &bufs, ComputeBuffer *out);
		virtual ~Pass();
	protected:
		virtual void BuildTables(RootSignature *rootSig) override;
		virtual void BindResources(ID3D12GraphicsCommandList *list) override;
		virtual void BarrierResources(CommandContext *cmd) override;
	private:
		std::vector<ComputeBuffer*>	mBufs;
		ComputeBuffer				*mOut;
	};
	Pass *CreatePass(ID3D12Device *dev, const u8 *cs, u32 size, const std::vector<ComputeBuffer*> &bufs,
		ComputeBuffer *out, u32 gx, u32 gy);

	GraphicsContext	*mGfxContext;
	Pass			*mDecode;
	Pass			*mRle;
	Pass			*mOutput;

	// GPU バッファ 
	ComputeBuffer	*mPixelRainbow;
	ComputeBuffer	*mSlotPix;		// [slot][4096]。フレームをまたいで保持 
	ComputeBuffer	*mSlotMeta;		// [slot*4] kind, fts 
	ComputeBuffer	*mRasters;		// [raster*8]
	ComputeBuffer	*mCtrl;			// [0]=pending 数、[4 + b*4] slot, kind, fts, pltBits 
	ComputeBuffer	*mCoef;			// float ビット [b][16][6][64]
	ComputeBuffer	*mCorr;			// [b*16 + mcu]
	ComputeBuffer	*mRleBuff;		// [b][RAIN_RLE_UINTS]
	ComputeBuffer	*mRleSize;		// [b]

	// CPU 側のラッチ 
	s32	mPending;
	s32	mRasterCount;
	std::vector<u32>	mCtrlCpu;
	std::vector<u32>	mCoefCpu;
	std::vector<u32>	mCorrCpu;
	std::vector<u32>	mRleCpu;
	std::vector<u32>	mRleSizeCpu;
	std::vector<u32>	mSlotMetaCpu;
	std::vector<u32>	mRasterCpu;
};

// アクセス関数 
RainRasterizer *CreateRainRasterizer(D3D12Graphics *gfx);
IRainRasterizer *AsIRainRasterizer(RainRasterizer *rasterizer);

}	// c62emu

#endif	// __C62EMU_RAIN_RASTERIZER_H__
