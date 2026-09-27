//--------------------------------------------------------------------------------------------------
// File		: c6273_TE_cop_mtx.cpp
// Desc		: AURORA TE 行列演算ユニット（コプロセッサ上位層）
//--------------------------------------------------------------------------------------------------
#include "c6273_TE_cop_mtx.h"
#include "interface/icmddispatcher.h"
#include <string.h>

namespace c62emu {
namespace c6273 {


//--------------------------------------------------------------------------------------------------
// TECopMtx
// Desc		: コンストラクタ 
// Param	: TEレジスタ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
TECopMtx::TECopMtx(TERegister *r)
{
	// 破棄しちゃダメ 
	mReg = r;

	// コア演算器 
	mCore = new TECopCore();
}
//--------------------------------------------------------------------------------------------------
// ~TECopMtx
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
TECopMtx::~TECopMtx()
{
	delete mCore;
}
	
//--------------------------------------------------------------------------------------------------
// matrixOp
// Desc		: 行列乗算 
// Param	: 種類 
//			: コマンド配列 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TECopMtx::matrixOp(u8 kind, const s16 *cmdWords)
{
	switch (kind) {
	case C62EMU_ICMD_DISPATCH_KIND_MTXOP_4x4_1015: MatrixOp4x4(cmdWords, false); break;
	case C62EMU_ICMD_DISPATCH_KIND_MTXOP_4x4_187:  MatrixOp4x4(cmdWords, true);  break;
	case C62EMU_ICMD_DISPATCH_KIND_MTXOP_3x3_1015: MatrixOp3x3(cmdWords, false); break;
	case C62EMU_ICMD_DISPATCH_KIND_MTXOP_3x3_187:  MatrixOp3x3(cmdWords, true);  break;
	case C62EMU_ICMD_DISPATCH_KIND_MTXOP_3x1_1015: MatrixOp3x1(cmdWords); break;
	}
}
//--------------------------------------------------------------------------------------------------
// matrixCopy
// Desc		: 行列コピー  
// Param	: 種類 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TECopMtx::matrixCopy(u8 kind)
{
	switch (kind) {
	case C62EMU_ICMD_DISPATCH_KIND_MTXCP_DS:
		// Dest -> SrcMtx（既存定義アドレスへの範囲コピー） 
		mReg->writeSourceMtx4x4(&mDest[0][0]);
		break;
 
	case C62EMU_ICMD_DISPATCH_KIND_MTXCP_DO:
		// Dest -> ObjMtx（既存定義アドレスへの範囲コピー） 
		mReg->writeObjectMtx(&mDest[0][0]);
		break;
 
	case C62EMU_ICMD_DISPATCH_KIND_MTXCP_DN:
		// Dest(先頭からの範囲、左上3x3) -> NormalMtx（既存定義アドレスへの範囲コピー） 
		{
			MTX3x3 n;
			for (int i = 0; i < 3; i++) {
				for (int j = 0; j < 3; j++) {
					n[i][j] = mDest[i][j];
				}
			}
			mReg->writeNormalMtx(&n[0][0]);
		}
		break;
 
	case C62EMU_ICMD_DISPATCH_KIND_MTXCP_DR:
		// Dest -> Result（MMIO同期。Result自体はTECopMtx内部の別変数） 
		memcpy(mResult, mDest, sizeof(mDest));
		break;
 
	case C62EMU_ICMD_DISPATCH_KIND_MTXCP_SR:
		// SrcMtx -> Result（MMIO同期） 
		mReg->readSourceMtx4x4(&mResult[0][0]);
		break;
 
	case C62EMU_ICMD_DISPATCH_KIND_MTXCP_RS:
		// Result -> SrcMtx（既存定義アドレスへの範囲コピー） 
		mReg->writeSourceMtx4x4(&mResult[0][0]);
		break;
 
	case C62EMU_ICMD_DISPATCH_KIND_MTXCP_DL1:
		// Dest(先頭からの範囲、1行目) -> Light1Vec（既存定義アドレスへの範囲コピー） 
		mReg->writeLight1Vec(mDest[0]);
		break;
 
	case C62EMU_ICMD_DISPATCH_KIND_MTXCP_DL2:
		// Dest(先頭からの範囲、1行目) -> Light2Vec（既存定義アドレスへの範囲コピー） 
		mReg->writeLight2Vec(mDest[0]);
		break;
	}
}
//--------------------------------------------------------------------------------------------------
// transformVertex
// Desc		: 頂点変換 
// Param	: 出力先 
//			: 入力
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TECopMtx::transformVertex(VEC4 out, const VEC3 in)
{
	VEC4 v = {
		in[0],
		in[1],
		in[2],
		(s16)(1 << 15),	// w=1 (1.0.15)
	};

	MTX4x4 objMtx;
	mReg->readObjectMtx(&objMtx[0][0]);

	// 演算 
	for (s32 i = 0; i < 4; i++) {
		s32 acc = 0;
		for (s32 j = 0; j < 4; j++) {
			acc += mCore->mul(objMtx[i][j], v[j]);
		}
		out[i] = mCore->output_1015(acc);
	}
}

//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// MatrixOp4x4
// Desc		: dest44 = cmd44 x src44
// Param	: コマンド配列 
//			: 出力フォーマットが1.8.7かどうか 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TECopMtx::MatrixOp4x4(const s16 *cmdWords, bool is187)
{
	s16 *cmd = (s16*)cmdWords;

	MTX4x4 cmdMtx;
	for (s32 i = 0; i < 4; i++) {
		for (s32 j = 0; j < 4; j++) {
			cmdMtx[i][j] = *cmd;
			cmd++;
		}
	}

	MTX4x4 srcMtx;
	mReg->readSourceMtx4x4(&srcMtx[0][0]);

	for (s32 i = 0; i < 4; i++) {
		for (s32 j = 0; j < 4; j++) {
			s32 acc = 0;
			for (s32 k = 0; k < 4; k++) {
				acc += mCore->mul(cmdMtx[i][k], srcMtx[k][j]);
			}
			mDest[i][j] = is187 ? mCore->output_187(acc) : mCore->output_1015(acc);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// MatrixOp3x3
// Desc		: dest33 = cmd33 x src33
// Param	: コマンド配列 
//			: 出力フォーマットが1.8.7かどうか 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TECopMtx::MatrixOp3x3(const s16 *cmdWords, bool is187)
{
	s16 *cmd = (s16*)cmdWords;

	MTX4x4 cmdMtx;
	for (s32 i = 0; i < 3; i++) {
		for (s32 j = 0; j < 3; j++) {
			cmdMtx[i][j] = *cmd;
			cmd++;
		}
	}

	MTX4x4 srcMtx;
	mReg->readSourceMtx4x4(&srcMtx[0][0]);

	for (s32 i = 0; i < 3; i++) {
		for (s32 j = 0; j < 3; j++) {
			s32 acc = 0;
			for (s32 k = 0; k < 3; k++) {
				acc += mCore->mul(cmdMtx[i][k], srcMtx[k][j]);
			}
			mDest[i][j] = is187 ? mCore->output_187(acc) : mCore->output_1015(acc);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// MatrixOp3x1
// Desc		: dest33 = src33 x cmd3
// Param	: コマンド配列 
//			: 出力フォーマットが1.8.7かどうか 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TECopMtx::MatrixOp3x1(const s16 *cmdWords)
{
	VEC3 cmdVec = {
		cmdWords[0],
		cmdWords[1],
		cmdWords[2],
	};

	MTX4x4 srcMtx;
	mReg->readSourceMtx4x4(&srcMtx[0][0]);

	VEC3 result;
	for (s32 i = 0; i < 3; i++) {
		s32 acc = 0;
		for (s32 j = 0; j < 3; j++) {
			acc += mCore->mul(srcMtx[i][j], cmdVec[j]);
		}
		result[i] = mCore->output_1015(acc);
	}

	// 結果をmDestに書き戻す 
	mDest[0][0] = result[0];
	mDest[0][1] = result[1];
	mDest[0][2] = result[2];
}

}	// c6273
}	// c62emu

