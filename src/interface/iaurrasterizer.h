//--------------------------------------------------------------------------------------------------
// File		: iaurrasterizer.h
// Desc		: AURORA用 ラスタライザーインターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IAUR_RASTERIZER_H__
#define	__C62EMU_IAUR_RASTERIZER_H__

#include "common/types.h"
#include "irasterizer.h"
#include "ipebus.h"
#include "itexturesource.h"

// VERTEX::I の「ライトなし」の印。ライト計算を行わなかったことを示す。
// ライト計算を行ったときのI（明るさの倍率）は、1.0.15（0〜0x7fff）。
// 下位15bitは、CのIの小数部。TEがZクリップで作った頂点だけが使い、ほかは0
#define C62EMU_AUR_LIGHT_NONE	(0x8000)

namespace c62emu {

class IAurRasterizer : public IRasterizer {
public:
	// TEがリジェクトとZクリップを済ませた頂点。デバイス座標のZ（65536 * z + 65535）は、必ず 0〜65535 に入る 
	struct VERTEX {
		s32	x, y, z;
		s32	rw;
		u16	u, v;	// 0〜255。小数部8bit 
		u16	I;		// ライトによる明るさの倍率（1.0.15）。C62EMU_AUR_LIGHT_NONEはライトなし
		u16 C;		// 色（12bit）。テクスチャ付きのときは、TE default color register
		u8	tex;	// 1=テクスチャ付き（u、vが有効）。0=なし
	};

	// スプライト1個の記述。SCT（Sprite control table）を、スプライトコントローラが解釈したもの。
	// Fnc 1, 2（通常表示）のxOff, yOff, xScan, yScanは、0, 0, 256(1.0), 0として渡す。
	// このため、描画側は、Fncによらず同じ式でスキャンできる。
	struct SPRITE {
		u8	fnc;			// Function level（1: 通常、2: 通常+Z比較、3: 回転・拡大縮小、4: パラメータテーブル）
		bool	hFlip;		// 左右反転 
		bool	vFlip;		// 上下反転 
		u8	bank;			// スプライトパターンのバンク 
		bool	cden;		// 衝突判定を行う 
		bool	pdd;		// ディスプレイ面へ書かない（MSTATのGSTD、FGSTを反映済み）
		bool	zcmp;		// Z比較 
		bool	zwen;		// Z書き込み 
		u8	cdIdx;			// 衝突判定の結果の格納先（CD result registerのフィールド）
		u8	flagSet;		// 衝突判定面へ書くビット 
		u8	flagChk;		// 衝突判定のマスク 
		s16	dispX, dispY;	// 表示位置（符号つき。Xは10bit、Yは9bit）
		u16	dispW, dispH;	// 表示サイズ（1〜256）
		u8	srcX, srcY;		// パターンの位置 
		u16	srcW, srcH;		// パターンのサイズ（1〜256）。Fnc 1, 2は、表示サイズと同じ 
		u16	z;				// Z値。Fnc 1は、PE clear Z value register 
		s16	xOff, yOff;		// スキャン基準点（整数）
		s16	xScan, yScan;	// スキャンベクタ（1.7.8）
		u32	rowTop;			// Fnc 4のとき、rows[]の先頭の位置。表示サイズのY（dispH）個 
	};

	// Fnc 4（パラメータテーブル）の、表示の1行分 
	struct SPRITE_ROW {
		s16	xOff, yOff;
		s16	xScan, yScan;
	};

	// Sprite window clip（ディスプレイ座標。両端を含む）
	struct SPRITE_WINDOW {
		u16	left, top, right, bottom;
	};

	IAurRasterizer() { }
	virtual ~IAurRasterizer() { }
	virtual u32 drawTriangle(
		const VERTEX v[3], const s16 *clip, const s16 *st, u16 cr, u16 meshPattern) = 0;

	// 線分（Poly line、Line list）の描画。引数は、drawTriangleと同じ（頂点が2つ）。
	virtual u32 drawLine(
		const VERTEX v[2], const s16 *clip, const s16 *st, u16 cr, u16 meshPattern) = 0;
		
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
		s32 shiftY) = 0;

	// メモリコントローラがPEを参照する口。三角形を積む時点で、PE mask / target / control registerを読む 
	virtual void attachPE(IPEBus *pe) = 0;

	// テクスチャバッファの読み出し口。テクスチャ付き三角形を積む時点で、そのバンクのスナップショットを取る 
	virtual void attachTexture(ITextureSource *t) = 0;

	// テクスチャバッファのバンクが書き換わった（PE、CPUのどちらからでも呼ぶ）
	virtual void onTextureWrite(u32 bank) = 0;

	// ラスターごとのラッチ。shiftXは、水平のずらし（EHB - VCEの表示開始ドット）
	virtual void latchRaster(s32 line, s32 shiftX) = 0;

	// バッファ操作。PEのmask / target registerは、積む時点の値を使う。
	// 座標は論理座標（320x200モードも256x256への変換は不要）。
	// fillBuffer: 矩形をd（Display）、z（Z）で埋める。
	// putImage: 矩形にイメージを書く。withZ=falseは[d]の並び（Zはdefault Z）、withZ=trueは[d,z]の並び 
	// Read pixel。座標は論理座標。RBSEL（PE target register）で、Display bufferかZ bufferかを選ぶ。
	// 積んだ順に、フレームの最後にGPUから読み戻しを発行する（待たない）。
	virtual void readPixel(u16 x, u16 y) = 0;

	// Read pixelの結果が、GPUを使わずに、すでに分かっているとき（Texture bufferから読んだ値）。
	// readPixel()と同じFIFOに、積んだ順で積む 
	virtual void pushReadValue(u16 value) = 0;

	// 読み戻した結果が、返す順に残っていれば真 
	virtual bool hasReadBack() = 0;

	// 結果を、積んだ順に1つ取り出す。GPUの読み戻しが、まだ終わっていなければ、ここで待つ（普通は終わっている）。
	// 結果がなければ偽 
	virtual bool pullReadBack(u16 *value) = 0;

	// DTT（Display to Texture copy）。swap()のあとに呼ぶ。新しくbackになった面（スワップ前のfront）の
	// Display buffer（物理256x256。1画素=u16）を、読み戻し用バッファへコピーするよう命令する。待たない。
	// 戻り値はチケット（0以上）。同時に持てるのは2つで、満杯なら-1 
	virtual s32 copyDisplay() = 0;

	// copyDisplay()したコピーが終わったか。待たない 
	virtual bool copyDone(s32 ticket) = 0;

	// コピーしたDisplay bufferを、outへ読む（256x256個のu16）。終わっていなければ、ここで待つ。
	// チケットは解放される。失敗なら偽 
	virtual bool fetchCopy(s32 ticket, u16 *out) = 0;

	// スプライトの描画。起動1回分（SCTの並び順）。積んだ順に、フレームの最後にGPUで実行する。
	// スプライトの描画は、PEを通らず、メモリコントローラへ直接行われる動作である。
	// 戻り値は、衝突判定の結果。CD result registerの並びの32bit（フィールドiが bit4i+3:4i。
	// フィールド0〜3がregister 0、4〜7がregister 1）。CDenのスプライトがなければ0。
	// 結果を求めるために、GPUの完了を待つ 
	virtual u32 drawSprites(
		const SPRITE *sprites, u32 count, const SPRITE_ROW *rows, u32 rowCount,
		const SPRITE_WINDOW &window) = 0;

	virtual void fillBuffer(u16 left, u16 top, u16 right, u16 bottom, u16 d, u16 z) = 0;
	virtual void putImage(
		u16 left, u16 top, u16 right, u16 bottom,
		const u16 *data, u32 words, bool withZ, u16 defaultZ) = 0;
};

}	// c62emu

#endif	//__C62EMU_IAUR_RASTERIZER_H__

