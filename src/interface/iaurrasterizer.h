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
// ライト計算を行ったときのI（明るさの倍率）は、1.0.15（0〜0x7fff）
#define C62EMU_AUR_LIGHT_NONE	(0x8000)

namespace c62emu {

class IAurRasterizer : public IRasterizer {
public:
	struct VERTEX {
		s32	x, y, z;
		s32	rw;
		s16	u, v;
		u16	I;		// ライトによる明るさの倍率（1.0.15）。C62EMU_AUR_LIGHT_NONEはライトなし
		u16 C;		// 色（12bit）。テクスチャ付きのときは、TE default color register
		u8	tex;	// 1=テクスチャ付き（u、vが有効）。0=なし
	};

	IAurRasterizer() { }
	virtual ~IAurRasterizer() { }
	virtual u32 drawTriangle(
		const VERTEX v[3], const s16 *clip, const s16 *st, u16 cr, u16 meshPattern) = 0;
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

	virtual void latchRaster(s32 line) = 0;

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

	virtual void fillBuffer(u16 left, u16 top, u16 right, u16 bottom, u16 d, u16 z) = 0;
	virtual void putImage(
		u16 left, u16 top, u16 right, u16 bottom,
		const u16 *data, u32 words, bool withZ, u16 defaultZ) = 0;
};

}	// c62emu

#endif	//__C62EMU_IAUR_RASTERIZER_H__

