//--------------------------------------------------------------------------------------------------
// File		: ikingrasterizer.h
// Desc		: KING用 ラスタライザーインターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IKING_RASTERIZER_H__
#define	__C62EMU_IKING_RASTERIZER_H__

#include "common/types.h"
#include "irasterizer.h"

#define	C62EMU_KING_BG_PLANES	(4)		// BG面の数 
#define	C62EMU_KING_BG_GROUPS	(33)	// 1ラインで保存するグループの数（8ドット単位のブロック -1 〜 31）

// PixelKing（KINGがHuC6261へ出す1ドット分のデータ。NtVce.csh の decodeKing と同じ形式）
//   bit31      : 1=ダイレクト（YUV888）、0=パレット
//   bit30-28   : C6272内のプライオリティで勝ったBG面の番号（0-3）
//   ダイレクト : bit23-16=Y, bit15-8=U, bit7-0=V（Y=0は出さない）
//   パレット   : bit7-0=パレットデータ（0=透明）。4色=(バンク<<2)|画素、16色=(バンク<<4)|画素、256色=画素
//   透明       : 0
#define	C62EMU_KING_PIXEL_DIRECT		(0x80000000u)
#define	C62EMU_KING_PIXEL_PLANE_SHIFT	(28)
#define	C62EMU_KING_HORIZONTAL_RESO		(256)

namespace c62emu {

class IKingRasterizer : public IRasterizer {
public:
	// BG面処理部がKRAMから取り出した、水平8ドット分のデータ 
	struct BGGROUP {
		u16	w[8];		// CGワード 
		u8	sub[8];		// 回転面のワード内の画素位置 
		u8	bank[8];	// BATのパレットバンク（w[] の位置ごと。非回転面ではすべて同じ値）
	};

	// BG面処理部が1ラインの間に取り出したデータと、そのラインのレジスタ（A側）
	struct BGLINE {
		BGGROUP	group[C62EMU_KING_BG_PLANES][C62EMU_KING_BG_GROUPS];
		u16	mode;		// REG.10 BG面形式 
		u16	priority;	// REG.12 BGプライオリティ 
		u8	fine[C62EMU_KING_BG_PLANES];	// 水平スクロールの下位3bit（微スクロール量）
	};

	IKingRasterizer() { }
	virtual ~IKingRasterizer() { }

	// raster は表示ライン（0-239）
	virtual void latchBgLine(s32 raster, const BGLINE *line) = 0;
};

}	// c62emu

#endif	//__C62EMU_IKING_RASTERIZER_H__

