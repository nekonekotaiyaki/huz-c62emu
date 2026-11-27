//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_6.cpp
// Desc		: AURORA コマンド Put image
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdop_6.h"

namespace c62emu {
namespace c6273 {

//--------------------------------------------------------------------------------------------------
// CmdOp6
// Desc		: コンストラクタ 
// Param	: PE
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdOp6::CmdOp6(ICmdDispatcher *pe)
{
	// 破棄しちゃダメ 
	mPE = pe;
}
//--------------------------------------------------------------------------------------------------
// ~CmdOp6
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdOp6::~CmdOp6()
{
}
//--------------------------------------------------------------------------------------------------
// exec
// Desc		: コマンドデコード処理 
// Param	: 入力コマンドワード 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
s32 CmdOp6::exec(u16 word)
{
	// ヘッダのコマンド長はヘッダ自身を含む。ターミネーションワードは含まない 
	u32 length = (mHeader & 0xff) - 1;

	// キャッシュ 
	mWordBuffer[mWordCounter++] = word;

	// 終了チェック 
	if (mWordCounter >= length) {
		if (mPE) {
			// ヘッダのオプション：0=D/Z bufferへ（default Z）、1=Texture bufferへ（未実装）、
			// 2=D/Z bufferへ（D/Z値つき）
			u32 option = (mHeader & 0x0f00) >> 8;
			switch (option) {
			case 0x0:
				mPE->putImage(C62EMU_ICMD_DISPATCH_KIND_TO_DZBUF, mWordBuffer, length);
				break;
			case 0x1:
				mPE->putImage(C62EMU_ICMD_DISPATCH_KIND_TO_TBUF, mWordBuffer, length);
				break;
			case 0x2:
				mPE->putImage(C62EMU_ICMD_DISPATCH_KIND_TO_DZBUF_DZ, mWordBuffer, length);
				break;
			}
		}
		return (C62EMU_CMD_OP_STAT_COMPLETE);
	}
	return (C62EMU_CMD_OP_STAT_CONTINUE);
}

}	// c6273
}	// c62emu

