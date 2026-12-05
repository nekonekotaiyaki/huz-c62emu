//--------------------------------------------------------------------------------------------------
// File		: cmdproc.cpp
// Desc		: AURORA コマンドプロセッサ 
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdproc.h"

// ヘッダ 
#define	CMD_HEADER_OPCODE_SHIFT	(12)
#define	CMD_HEADER_OPTION_SHIFT	(8)
#define	CMD_HEADER_OPCODE_MASK	(0xf000)
#define	CMD_HEADER_OPTION_MASK	(0x0f00)
#define	CMD_HEADER_LENGTH_MASK	(0x00ff)

// ターミネーションコード 
#define	CMD_TERMINATION_WORD	(0xbeef)


namespace c62emu {
namespace c6273 {

//--------------------------------------------------------------------------------------------------
// CmdProcessor
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdProcessor::CmdProcessor()
{
}
//--------------------------------------------------------------------------------------------------
// ~CmdProcessor
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdProcessor::~CmdProcessor()
{
	for (auto &it : mCmdTable) {
		delete it.second;
	}
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdProcessor::reset()
{
	mCurrentOp = nullptr;
}
//--------------------------------------------------------------------------------------------------
// fetch
// Desc		: コマンドワードフェッチ 
// Param	: ワード 
// Return	:  0=終了 
//			:  1=継続 
//			: -1=エラー 
//--------------------------------------------------------------------------------------------------
s32 CmdProcessor::fetch(u16 word)
{
	// ヘッダ 
	if (!mCurrentOp) {
		u32 opcode = (word & CMD_HEADER_OPCODE_MASK) >> CMD_HEADER_OPCODE_SHIFT;
		mCurrentOp = mCmdTable[opcode];
		s32 result = mCurrentOp->setHeader(word);

		// ヘッダだけで終わるコマンド（Read PE register、Matrix copyなど）は、ここで完了する。
		// 現在のコマンドを残すと、次のコマンドのヘッダが、データとして読まれてしまう 
		if (result == C62EMU_CMD_OP_STAT_COMPLETE) {
			mCurrentOp = nullptr;
		}
		return (result);
	}

	// 処理 
	s32 result = mCurrentOp->exec(word);
	if (result == C62EMU_CMD_OP_STAT_COMPLETE) {
		mCurrentOp = nullptr;
	}
	return (result);
}


}	// c6273
}	// c62emu

