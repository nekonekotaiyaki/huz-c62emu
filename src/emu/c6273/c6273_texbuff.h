//--------------------------------------------------------------------------------------------------
// File		: c6273_texbuff.h
// Desc		: AURORA テクスチャバッファ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_TEXBUFF_H__
#define	__C62EMU_C6273_TEXBUFF_H__

#include "common/types.h"

// 1バンク = 256x256テクセル（64K）。バンク数の最大はConfig registerのTSZで32 
#define	C6273_TBUFF_BANK_SIZE	(65536)
#define	C6273_TBUFF_BANK_MAX	(32)

namespace c62emu {
namespace c6273 {

class TextureBuffer {
public:
	TextureBuffer();
	virtual ~TextureBuffer();

	// 実機のサイズ（バンク数）。Config registerのTSZと合わせる。確保は常に最大 
	void setBankCount(u32 banks);
	inline u32 bankCount() {
		return (mBankCount);
	}

	// 2次元アドレス(x, y)は、バンク内の1次元アドレス n = x + 256y に直して扱う。
	// nがバンクの終わり（64K）を超える、またはバンクが実機のサイズの外のときは、範囲外。
	// 読み出し: テクセルへのポインタ。範囲外はnullptr 
	// 書き込み: 下位9bitを書く。範囲外は書かずにfalse 
	u16 *readPixel(u32 bank, u32 x, u32 y);
	bool writePixel(u32 bank, u32 x, u32 y, u16 data);

	// バンクの先頭。実機のサイズの外はnullptr 
	inline const u16 *bankData(u32 bank) {
		return ((bank < mBankCount) ? mTBuff[bank][0] : nullptr);
	}

	// 1ラスター（256テクセル）の先頭 
	inline u16 *getScanline(u32 bank, u32 y) {
		return (mTBuff[bank & 0x1f][y & 0xff]);
	}

private:
	u16 *Address(u32 bank, u32 x, u32 y);

	u32	mBankCount;
	u16	*mRAM;
	u16	*mTBuff[C6273_TBUFF_BANK_MAX][256];
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_TEXBUFF_H__
