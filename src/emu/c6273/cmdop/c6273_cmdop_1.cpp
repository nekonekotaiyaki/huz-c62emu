//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_1.cpp
// Desc		: AURORA コマンド Triangle strip
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdop_1.h"

namespace c62emu {
namespace c6273 {

//--------------------------------------------------------------------------------------------------
// CmdOp1
// Desc		: コンストラクタ 
// Param	: TE
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdOp1::CmdOp1(ICmdDispatcher *te)
{
	// 破棄しちゃダメ 
	mTE = te;
}
//--------------------------------------------------------------------------------------------------
// ~CmdOp1
// Desc		: デストラクタ 
// Param	: なし  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdOp1::~CmdOp1()
{
}
//--------------------------------------------------------------------------------------------------
// setHeader
// Desc		: コマンドヘッダを取り込む 
// Param	: 入力コマンドワード 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
s32 CmdOp1::setHeader(u16 word)
{
	mVertexIndex = 0;

	// mGroupCounterを初期化する 
	CmdOp::setHeader(word);
	return (C62EMU_CMD_OP_STAT_CONTINUE);
}
//--------------------------------------------------------------------------------------------------
// exec
// Desc		: コマンドデコード処理 
// Param	: 入力コマンドワード 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
s32 CmdOp1::exec(u16 word)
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
s32 CmdOp1::Decode(u16 word)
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
u32 CmdOp1::VertexWords(u8 option) const
{
	switch (option) {
	case 0x0:	// [c,x,y,z]
		return (4);
	case 0x1:	// [c,x,y,z,nx,ny,nz]
		return (7);
	case 0x2:	// 最初の2頂点は[x,y,z]。3頂点目から[c,x,y,z,fnx,fny,fnz]（面の色と法線は三角形の最後の頂点に付く）
		return ((mVertexIndex < 2) ? 3 : 7);
	case 0x4:	// [u,v,x,y,z]
		return (5);
	case 0x5:	// [u,v,x,y,z,nx,ny,nz]
		return (8);
	case 0x6:	// 最初の2頂点は[u,v,x,y,z]。3頂点目から[u,v,x,y,z,fnx,fny,fnz]
		return ((mVertexIndex < 2) ? 5 : 8);
	case 0x8:	// [x,y,z]
		return (3);
	case 0x9:	// [x,y,z,nx,ny,nz]
		return (6);
	case 0xa:	// 最初の2頂点は[x,y,z]。3頂点目から[x,y,z,fnx,fny,fnz]
		return ((mVertexIndex < 2) ? 3 : 6);		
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
s32 CmdOp1::DecodeVertex(u8 option, u16 word)
{
	// バッファリング 
	mWordBuffer[mGroupCounter++] = word;

	// 1頂点分溜まったらフラッシュ 
	if (mGroupCounter == VertexWords(option)) {
		switch (option) {
		case 0x0:
			mTE->pushStripV(mWordBuffer, (u8)mVertexIndex);
			break;
		case 0x1:
			mTE->pushStripVG(mWordBuffer, (u8)mVertexIndex);
			break;
		case 0x2:
			mTE->pushStripVF(mWordBuffer, (u8)mVertexIndex);
			break;
		case 0x4:
			mTE->pushStripT(mWordBuffer, (u8)mVertexIndex);
			break;
		case 0x5:
			mTE->pushStripTG(mWordBuffer, (u8)mVertexIndex);
			break;
		case 0x6:
			mTE->pushStripTF(mWordBuffer, (u8)mVertexIndex);
			break;
		case 0x8:
			mTE->pushStripD(mWordBuffer, (u8)mVertexIndex);
			break;
		case 0x9:
			mTE->pushStripDG(mWordBuffer, (u8)mVertexIndex);
			break;
		case 0xa:
			mTE->pushStripDF(mWordBuffer, (u8)mVertexIndex);
			break;
		}
		mVertexIndex++;
		mGroupCounter = 0;
	}
	return (C62EMU_CMD_OP_STAT_CONTINUE);
}

}	// c6273
}	// c62emu

