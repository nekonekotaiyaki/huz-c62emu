//--------------------------------------------------------------------------------------------------
// File		: itexturesource.h
// Desc		: AURORA テクスチャバッファの読み出し口
//			: （ラスタライザーが、テクスチャのスナップショットを取る）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ITEXTURE_SOURCE_H__
#define	__C62EMU_ITEXTURE_SOURCE_H__

#include "common/types.h"

namespace c62emu {

class ITextureSource {
public:
	ITextureSource() { }
	virtual ~ITextureSource() { }

	// バンクの先頭（256x256テクセル、1テクセル=u16の下位9bit、1行256テクセルで下へ並ぶ）。
	// 実機のサイズ（Config registerのTSZ）の外のバンクはnullptr 
	virtual const u16 *buffer(u32 n) = 0;

	// バンクの内容を、いま使える状態にする。保留中の書き込み（DTT）があれば、ここで確定する（待つことがある）。
	// スナップショットを取る、または、使い回す前に呼ぶ 
	virtual void settle(u32 n) = 0;
};

}	// c62emu

#endif	// __C62EMU_ITEXTURE_SOURCE_H__

