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
#include <deque>
#include <vector>

// 解像度 
#define	AUR_VCE_HORIZONTAL_RESO	(342)	// 7MHzのとき（341.33ドット）。5MHzでは、左の256だけを使う 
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
	virtual u32 drawLine(
		const VERTEX v[2], const s16 *clip, const s16 *st, u16 cr, u16 meshPattern) override;
	virtual void swap(
		u16 dpctl,
		u16 peControl,
		u16 icMask,
		u16 clearZ,
		u16 clearColor,
		u16 clearMask,
		u16 clearTexture,
		u16 cwtXOffset,
		u16 cwtYOffset,
		u16 frameControl,
		s32 shiftY) override;
	virtual void attachPE(IPEBus *pe) override;
	virtual void attachTexture(ITextureSource *t) override;
	virtual void onTextureWrite(u32 bank) override;
	virtual void latchRaster(s32 line, s32 shiftX) override;
	virtual void readPixel(u16 x, u16 y) override;
	virtual void pushReadValue(u16 value) override;
	virtual bool hasReadBack() override;
	virtual bool pullReadBack(u16 *value) override;
	virtual s32 copyDisplay() override;
	virtual bool copyDone(s32 ticket) override;
	virtual bool fetchCopy(s32 ticket, u16 *out) override;
	virtual u32 drawSprites(
		const SPRITE *sprites, u32 count, const SPRITE_ROW *rows, u32 rowCount,
		const SPRITE_WINDOW &window) override;
	virtual void fillBuffer(u16 left, u16 top, u16 right, u16 bottom, u16 d, u16 z) override;
	virtual void putImage(
		u16 left, u16 top, u16 right, u16 bottom,
		const u16 *data, u32 words, bool withZ, u16 defaultZ) override;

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
		u32	overlayLut[3];	// Overlay LUT[1..3]
		s32	shiftX;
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
	// Read pixelの結果は、FIFOで返す。FIFOの1つが、Read pixel 1つ。
	// 結果の値は、GPUが書く。1フレームぶん（バッチ）まとめて、フレームの終わりに読み戻す 
	struct READ_ENTRY {
		u32		batch;		// 結果が入っているバッチの番号 
		u32		index;		// バッチの中の位置 
		bool	z;			// 真=Z buffer、偽=Display buffer（RBSEL）
		bool	fixed;		// 真=値が分かっている（GPUを使わない）
		u16		value;		// fixedのときの値 
	};
	struct READ_BATCH {
		std::vector<u32>	results;	// 結果（D | Z<<16）。読み戻したあと 
		u32		dest;					// 読み戻し用バッファの面 
		u32		count;					// エントリの数 
		u32		remaining;				// まだ返していないエントリの数 
		bool	fetched;				// 結果を読み戻した 
	};
	struct RASTER {
		u32	front;			// そのラスターで読むバッファ 
		u32	pos;			// そのラスターの時点までに積まれたPE_PROCESSの数 
		u32	dpctl;			// Display control register。HCE（Hidden clear）をVideo outが見る 
		u32	clearColor;		// PE clear color value register。Hidden clearの未描画の画素に使う 
		u32	clearMask;		// PE clear mask register 
		u32	overlayLut[3];	// Overlay LUT[1..3]。オーバーレイ面の2bitを12bitへ拡張する 
		s32	shiftX;			// 水平のずらし（EHB - VCE表示開始ドット）
	};

	s32 InitBuffers(ID3D12Device *dev);
	void SetupVertex(
		TRIANGLE::POINT *out,
		const IAurRasterizer::VERTEX &v,
		const s16 *st,
		u16 cr);
	bool SetupLine(
		TRIANGLE *out,
		const IAurRasterizer::VERTEX v[2],
		const s16 *clip,
		const s16 *st,
		u16 cr);
	bool SetupTriangle(
		TRIANGLE *out,
		const IAurRasterizer::VERTEX v[3],
		const s16 *clip,
		const s16 *st,
		u16 cr);
	s32 TransferLines(const RASTER *r, u32 first, u32 end);
	void IssueReadBatch();
	void FetchBatch(READ_BATCH *b);
	void LatchSlot(RASTER *r, u32 pos, s32 shiftX);
	u32 TextureSlot(u32 bank);

	GraphicsContext	*mGfxContext;
	Rasterizer		*mCompute;
	AurFrameProcess	*mFrame;
	IPEBus			*mPE;
	ITextureSource	*mTexSrc;
	ComputeBuffer	*mDBuff[2];	
	ConstantBuffer	*mCtl;
	u32	mBack;
	std::deque<READ_ENTRY>	mReadFifo;	// 返す順。フレームの終わりに、mReadCurから移す 
	std::vector<READ_ENTRY>	mReadCur;	// いまのフレームで積んだエントリ 
	u32	mReadGpu;						// そのうち、GPUが結果を書くエントリの数 
	std::deque<READ_BATCH>	mBatches;	// 読み戻しのバッチ。先頭の番号がmBatchBase 
	u32	mBatchBase;						// mBatchesの先頭のバッチの番号 
	u32	mDest;							// 次に使う、読み戻し用バッファの面 
	u32	mDropped;						// キュー満杯で捨てた三角形の数 
	u32	mSwapsInFrame;					// 前のdispatch()からのスワップの数。DTTのコピー元が描き終わっているかの判断に使う 
	bool	mDttUsed[2];				// DTTのコピーの面（チケット）が使用中 
	// テクスチャのスナップショット。バンクごとの版数は、書き込みのたびに進む。
	// スナップショットは、版数が変わっていれば、三角形を積む時点でバンクから取る。
	// 取ったスナップショットの番号は、バンクごとに、1フレーム（dispatch()）の間だけ覚える 
	u32	mTexVersion[32];				// バンクの版数 
	s32	mTexSlot[32];					// いまのフレームで取った最新のスナップショットの番号。-1=なし 
	u32	mTexSlotVersion[32];			// そのスナップショットを取ったときの版数 
	FRAME	mFrameReg;
	RASTER	mRaster[AUR_VCE_VERTICAL_RESO];
};

// アクセス関数 
AurRasterizer *CreateAurRasterizer(D3D12Graphics *gfx);
IRasterizer *AsIRasterizer(AurRasterizer *rasterizer);

}	// c62emu

#endif	// __C62EMU_AUR_RASTERIZER_H__
		
