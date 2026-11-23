//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_a.cpp
// Desc		: AURORA コマンド Misc command
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdop_a.h"

namespace c62emu {
namespace c6273 {

//--------------------------------------------------------------------------------------------------
// CmdOpA
// Desc		: コンストラクタ 
// Param	: TE
//			: PE
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdOpA::CmdOpA(ICmdDispatcher *te, ICmdDispatcher *pe)
{
	// 破棄しちゃダメ 
	mTE = te;
	mPE = pe;
}
//--------------------------------------------------------------------------------------------------
// ~CmdOpA
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdOpA::~CmdOpA()
{
}
//--------------------------------------------------------------------------------------------------
// setHeader
// Desc		: コマンドヘッダを取り込む 
// Param	: 入力コマンドワード 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
s32 CmdOpA::setHeader(u16 word)
{
	// 基底クラスの処理をまず走らせる 
	// ステータスは継続で返ってくる 
	CmdOp::setHeader(word);

	// ヘッダのみのコマンドをここで処理する 
	u32 option = (word & 0x0f00) >> 8;
	switch (option) {
	case 0x2: return (TEsync());
	case 0x8: return (MatrixCopy(C62EMU_ICMD_DISPATCH_KIND_MTXCP_DS));
	case 0x9: return (MatrixCopy(C62EMU_ICMD_DISPATCH_KIND_MTXCP_DO));
	case 0xa: return (MatrixCopy(C62EMU_ICMD_DISPATCH_KIND_MTXCP_DN));
	case 0xb: return (MatrixCopy(C62EMU_ICMD_DISPATCH_KIND_MTXCP_DR));
	case 0xc: return (MatrixCopy(C62EMU_ICMD_DISPATCH_KIND_MTXCP_SR));
	case 0xd: return (MatrixCopy(C62EMU_ICMD_DISPATCH_KIND_MTXCP_RS));
	case 0xe: return (MatrixCopy(C62EMU_ICMD_DISPATCH_KIND_MTXCP_DL1));
	case 0xf: return (MatrixCopy(C62EMU_ICMD_DISPATCH_KIND_MTXCP_DL2));
	}

	// その他は継続 
	return (C62EMU_CMD_OP_STAT_CONTINUE);
}
//--------------------------------------------------------------------------------------------------
// exec
// Desc		: コマンドデコード処理 
// Param	: 入力コマンドワード 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
s32 CmdOpA::exec(u16 word)
{
	u32 option = (mHeader & 0x0f00) >> 8;
	switch (option) {
	case 0x0: return (Fillbuffer(word));
	case 0x1: return (Vertextest(word));
	case 0x3: return (MatrixOp(C62EMU_ICMD_DISPATCH_KIND_MTXOP_3x1_1015, word));
	case 0x4: return (MatrixOp(C62EMU_ICMD_DISPATCH_KIND_MTXOP_4x4_1015, word));
	case 0x5: return (MatrixOp(C62EMU_ICMD_DISPATCH_KIND_MTXOP_3x3_1015, word));
	case 0x6: return (MatrixOp(C62EMU_ICMD_DISPATCH_KIND_MTXOP_4x4_187, word));
	case 0x7: return (MatrixOp(C62EMU_ICMD_DISPATCH_KIND_MTXOP_3x3_187, word));
	}
	return (C62EMU_CMD_OP_STAT_ERROR);
}

//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// Fillbuffer
// Desc		: Fill bufferコマンドのデコード 
// Param	: コマンドワード 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
s32 CmdOpA::Fillbuffer(u16 word)
{
	u32 length = (mHeader & 0xff) - 1;

	// キャッシュ 
	mWordBuffer[mWordCounter++] = word;

	// 終了チェック 
	if (mWordCounter >= length) {
		if (mPE) {
			u16 left = mWordBuffer[0];
			u16 top = mWordBuffer[1];
			u16 right = mWordBuffer[2];
			u16 bottom = mWordBuffer[3];
			u16 d = mWordBuffer[4];
			u16 z = mWordBuffer[5];
			mPE->fillbuffer(left, top, right, bottom, d, z);
		}
		return (C62EMU_CMD_OP_STAT_COMPLETE);
	}
	return (C62EMU_CMD_OP_STAT_CONTINUE);
}
//--------------------------------------------------------------------------------------------------
// Vertextest
// Desc		: Vertex testコマンドのデコード 
// Param	: コマンドワード 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
s32 CmdOpA::Vertextest(u16 word)
{
	u32 length = (mHeader & 0xff) - 1;

	// キャッシュ 
	mWordBuffer[mWordCounter++] = word;

	// 終了チェック 
	if (mWordCounter >= length) {
		if (mTE) {
			mTE->vertextest((s16*)mWordBuffer, length);
		}
		return (C62EMU_CMD_OP_STAT_COMPLETE);
	}
	return (C62EMU_CMD_OP_STAT_CONTINUE);
}
//--------------------------------------------------------------------------------------------------
// TEsync
// Desc		: TE syncコマンドのデコード 
// Param	: なし 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
s32 CmdOpA::TEsync()
{
	if (mTE) {
		mTE->syncTE();
	}
	return (C62EMU_CMD_OP_STAT_COMPLETE);
}
//--------------------------------------------------------------------------------------------------
// MatrixOp
// Desc		: Matrix op コマンドのデコード 
// Param	: コピーの種類  
//			: コマンドワード 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
s32 CmdOpA::MatrixOp(u8 kind, u16 word)
{
	u32 length = (mHeader & 0xff) - 1;

	// キャッシュ 
	mWordBuffer[mWordCounter++] = word;

	// 終了チェック 
	if (mWordCounter >= length) {
		if (mTE) {
			mTE->matrixOp(kind, (s16*)mWordBuffer);
		}
		return (C62EMU_CMD_OP_STAT_COMPLETE);
	}
	return (C62EMU_CMD_OP_STAT_CONTINUE);
}
//--------------------------------------------------------------------------------------------------
// MatrixCopy
// Desc		: Matrix copy コマンドのデコード 
// Param	: コピーの種類  
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
s32 CmdOpA::MatrixCopy(u8 kind)
{
	if (mTE) {
		mTE->matrixCopy(kind);
	}
	return (C62EMU_CMD_OP_STAT_COMPLETE);
}

}	// c6273
}	// c62emu

