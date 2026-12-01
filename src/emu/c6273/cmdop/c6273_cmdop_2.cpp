//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_2.cpp
// Desc		: AURORA コマンド Triangle list
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdop_2.h"

namespace c62emu {
namespace c6273 {

//--------------------------------------------------------------------------------------------------
// CmdOp2
// Desc		: コンストラクタ 
// Param	: TE
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdOp2::CmdOp2(ICmdDispatcher *te)
{
	// 破棄しちゃダメ 
	mTE = te;
}
//--------------------------------------------------------------------------------------------------
// ~CmdOp2
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdOp2::~CmdOp2()
{
}
//--------------------------------------------------------------------------------------------------
// setHeader
// Desc		: コマンドヘッダを取り込む 
// Param	: 入力コマンドワード 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
s32 CmdOp2::setHeader(u16 word)
{
	// mGroupCounterを初期化する 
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
s32 CmdOp2::exec(u16 word)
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
s32 CmdOp2::Decode(u16 word)
{
	u8 option = (mHeader >> 8) & 0xf;
	s32 result = C62EMU_CMD_OP_STAT_ERROR;
	switch (option) {
	case 0x0:	// 頂点カラー、法線なし 
	case 0x1:	// 頂点カラー、頂点法線 
	case 0x2:	// 面カラー、面法線 
	case 0x4:	// テクスチャ、法線なし 
	case 0x5:	// テクスチャ、頂点法線 
	case 0x6:	// テクスチャ、面法線 
	case 0x8:	// default color、法線なし 
	case 0x9:	// default color、頂点法線 
	case 0xa:	// default color、面法線
		result = DecodeTriangle(option, word);
		break;
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// TriangleWords
// Desc		: 三角形1つのワード数 
// Param	: オプション 
// Return	: ワード数 
//--------------------------------------------------------------------------------------------------
u32 CmdOp2::TriangleWords(u8 option) const
{
	switch (option) {
	case 0x0:	// [c,x,y,z] x3
		return (4 * 3);
	case 0x1:	// [c,x,y,z,nx,ny,nz] x3
		return (7 * 3);
	case 0x2:	// [x,y,z][x,y,z][c][x,y,z][fnx,fny,fnz]（面の色と法線は最後の頂点に付く）
		return (3 + 3 + 1 + 3 + 3);
	case 0x4:	// [u,v,x,y,z] x3
		return (5 * 3);
	case 0x5:	// [u,v,x,y,z,nx,ny,nz] x3
		return (8 * 3);
	case 0x6:	// [u,v,x,y,z] x3, [fnx,fny,fnz]
		return (5 * 3 + 3);
	case 0x8:	// [x,y,z] x3
		return (3 * 3);
	case 0x9:	// [x,y,z,nx,ny,nz] x3
		return (6 * 3);
	case 0xa:	// [x,y,z] x3, [fnx,fny,fnz]
		return (3 * 3 + 3);		
	}
	return (4 * 3);
}
//--------------------------------------------------------------------------------------------------
// DecodeTriangle
// Desc		: 三角形を溜めて、1つ分そろったらTEへ渡す 
// Param	: オプション 
//			: コマンドワード 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
s32 CmdOp2::DecodeTriangle(u8 option, u16 word)
{
	// バッファリング 
	mWordBuffer[mGroupCounter++] = word;

	// 三角形1つ分溜まったらフラッシュ 
	if (mGroupCounter == TriangleWords(option)) {
		switch (option) {
		case 0x0:
			mTE->pushTriangleV(mWordBuffer);
			break;
		case 0x1:
			mTE->pushTriangleVG(mWordBuffer);
			break;
		case 0x2:
			mTE->pushTriangleVF(mWordBuffer);
			break;
		case 0x4:
			mTE->pushTriangleT(mWordBuffer);
			break;
		case 0x5:
			mTE->pushTriangleTG(mWordBuffer);
			break;
		case 0x6:
			mTE->pushTriangleTF(mWordBuffer);
			break;
		case 0x8:
			mTE->pushTriangleD(mWordBuffer);
			break;
		case 0x9:
			mTE->pushTriangleDG(mWordBuffer);
			break;
		case 0xa:
			mTE->pushTriangleDF(mWordBuffer);
			break;
		}
		mGroupCounter = 0;
	}
	return (C62EMU_CMD_OP_STAT_CONTINUE);
}

}	// c6273
}	// c62emu

