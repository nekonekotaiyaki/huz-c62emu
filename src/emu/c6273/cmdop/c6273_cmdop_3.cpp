//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_3.cpp
// Desc		: AURORA コマンド Poly line
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdop_3.h"

namespace c62emu {
namespace c6273 {

//--------------------------------------------------------------------------------------------------
// CmdOp3
// Desc		: コンストラクタ 
// Param	: TE
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdOp3::CmdOp3(ICmdDispatcher *te)
{
	// 破棄しちゃダメ 
	mTE = te;
	
	mGroupCounter = 0;
	mVertexIndex = 0;
}
//--------------------------------------------------------------------------------------------------
// ~CmdOp3
// Desc		: デストラクタ 
// Param	: なし  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdOp3::~CmdOp3()
{
}
//--------------------------------------------------------------------------------------------------
// setHeader
// Desc		: コマンドヘッダを取り込む 
// Param	: 入力コマンドワード 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
s32 CmdOp3::setHeader(u16 word)
{
	mVertexIndex = 0;
	mGroupCounter = 0;

	// mWordCounterなどを初期化する 
	CmdOp::setHeader(word);

	// ヘッダの長さで続くか決める 
	u32 length = (mHeader & 0xff) - 1;
	if (length == 0) {
		return (C62EMU_CMD_OP_STAT_COMPLETE);
	}
	return (C62EMU_CMD_OP_STAT_CONTINUE);
}
//--------------------------------------------------------------------------------------------------
// exec
// Desc		: コマンドデコード処理 
// Param	: 入力コマンドワード 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
s32 CmdOp3::exec(u16 word)
{
	u32 length = (mHeader & 0xff) - 1;
	s32 result = Decode(word);
	if (++mWordCounter >= length) {
		return (C62EMU_CMD_OP_STAT_COMPLETE);
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// Decode
// Desc		: オプション毎のデコードを呼ぶ 
// Param	: コマンドワード 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
s32 CmdOp3::Decode(u16 word)
{
	u8 option = (mHeader >> 8) & 0xf;
	s32 result = C62EMU_CMD_OP_STAT_ERROR;
	switch (option) {
	case 0x0:	// 頂点カラー、法線なし 
	case 0x1:	// 頂点カラー、頂点法線 
	case 0x2:	// 面カラー、面法線 
	case 0x8:	// default color、法線なし 
	case 0x9:	// default color、頂点法線 
	case 0xa:	// default color、面法線
		result = DecodeVertex(option, word);
		break;
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// VertexWords
// Desc		: これから溜める頂点のワード数 
// Param	: オプション 
// Return	: ワード数 
//--------------------------------------------------------------------------------------------------
u32 CmdOp3::VertexWords(u8 option) const
{
	switch (option) {
	case 0x0:	// [c,x,y,z]
		return (4);
	case 0x1:	// [c,x,y,z,nx,ny,nz]
		return (7);
	case 0x2:	// 最初の頂点は[x,y,z]。2頂点目から[c,x,y,z,fnx,fny,fnz]（面の色と法線は線分の終点の頂点に付く）
		return ((mVertexIndex < 1) ? 3 : 7);
	case 0x8:	// [x,y,z]
		return (3);
	case 0x9:	// [x,y,z,nx,ny,nz]
		return (6);
	case 0xa:	// 最初の頂点は[x,y,z]。2頂点目から[x,y,z,fnx,fny,fnz]
		return ((mVertexIndex < 1) ? 3 : 6);
	}
	return (4);
}
//--------------------------------------------------------------------------------------------------
// DecodeVertex
// Desc		: 頂点を溜めて、1頂点分そろったらTEへ渡す 
// Param	: オプション 
//			: コマンドワード 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
s32 CmdOp3::DecodeVertex(u8 option, u16 word)
{
	// バッファリング 
	mWordBuffer[mGroupCounter++] = word;

	// 1頂点分溜まったらフラッシュ 
	if (mGroupCounter == VertexWords(option)) {
		mTE->pushPolyline(option, mWordBuffer, (u8)mVertexIndex);
		mVertexIndex++;
		mGroupCounter = 0;
	}
	return (C62EMU_CMD_OP_STAT_CONTINUE);
}

}	// c6273
}	// c62emu

