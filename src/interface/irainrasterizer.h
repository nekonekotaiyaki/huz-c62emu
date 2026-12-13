//--------------------------------------------------------------------------------------------------
// File		: irainrasterizer.h
// Desc		: RAINBOW用 ラスタライザーインターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IRAIN_RASTERIZER_H__
#define	__C62EMU_IRAIN_RASTERIZER_H__

#include "common/types.h"
#include "irasterizer.h"

#define	C62EMU_RAIN_MCUS_PER_BLOCK	(16)	// 16ラスターブロックのMCU数 
#define	C62EMU_RAIN_BLOCK_PIXELS	(256 * 16)
#define	C62EMU_RAIN_SLOTS			(32)	// ラスタライザ側で保持するブロックの数（リング）

namespace c62emu {

class IRainRasterizer : public IRasterizer {
public:
	enum {
		KIND_DCT = 0,	// フルカラー自然画像 
		KIND_RLE = 1,	// パレット画像 
	};

	// R-RAM のスワップ時に渡す、16ラスター分の伸長データ（まだ画素にはなっていない）。
	// ポインタは呼び出しの間だけ有効。ラスタライザ側でコピーすること。
	struct BLOCK {
		u32			kind;
		// DCT 
		// 逆量子化済み係数 [16MCU][6面(Y1,Y2,Y3,Y4,U,V)][64]。自然順（ジグザグ解除後）。
		// NRL（ヌルラン）のMCUは係数0 
		const s32	*coef;
		// MCUごとの補正値 [16][3]=Y,U,V。通常は 0x80。NRLのときは NR レジスタ ^ 0x80。
		// 画素 = clamp(IDCT + 補正値, 0, 255)
		const u8	*corr;
		// RLE 
		u32			pltBits;	// パレットビット数（4-7）
		const u8	*rle;		// トークン列（バイト）
		u32			rleSize;
		// ブロックノイズフィルタ（R01 FTS）
		u8			fts;
	};

	// 1ラスターごとの出力情報 
	struct RASTER {
		s32	slot;		// 表示するブロックのスロット。-1 = 透明 
		s32	row;		// ブロック内のラスター位置 0-15 
		s32	scx;		// R00 水平スクロール（符号付き -256〜255）
		s32	hsr;		// R05 水平同期調整（符号付き。CAUTION: 現状ラスタライザ側は無視）
		u8	cylinder;	// R01 CHR 
		u8	filterB;	// ブロック間の垂直フィルタを行う（nextSlot の row 0 との間）
		s32	nextSlot;	// filterB のときの次ブロック 
	};

	IRainRasterizer() { }
	virtual ~IRainRasterizer() { }

	// R-RAM のスワップ。slot は 0-(C62EMU_RAIN_SLOTS-1) のリング番号 
	virtual void latchBlock(s32 slot, const BLOCK *block) = 0;

	// ラスターごと。呼び出し回数が、フレーム先頭からのラスター番号（0-261）になる。
	// dispatch() でカウントが戻る。表示ライン = ラスター番号 - C62EMU_VIDEO_TOP_LINE 
	virtual void latchRaster(const RASTER *raster) = 0;
};

}	// c62emu

#endif	//__C62EMU_IRAIN_RASTERIZER_H__

