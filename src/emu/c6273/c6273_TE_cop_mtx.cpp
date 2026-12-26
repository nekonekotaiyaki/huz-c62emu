//--------------------------------------------------------------------------------------------------
// File		: c6273_TE_cop_mtx.cpp
// Desc		: AURORA TE 行列演算ユニット（コプロセッサ上位層）
//--------------------------------------------------------------------------------------------------
#include "c6273_TE_cop_mtx.h"
#include "c6273_icmddispatcher.h"
#include <string.h>

namespace c62emu {
namespace c6273 {


//--------------------------------------------------------------------------------------------------
// TECopMtx
// Desc		: コンストラクタ 
// Param	: TEレジスタ 
//			: コア演算器（TEに1つ。ライト演算ユニットと共有する）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
TECopMtx::TECopMtx(TERegister *r, TECopCore *core)
{
	// 破棄しちゃダメ 
	mReg = r;
	mCore = core;
}
//--------------------------------------------------------------------------------------------------
// ~TECopMtx
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
TECopMtx::~TECopMtx()
{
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
	case C6273_ICMD_DISPATCH_KIND_MTXOP_4x4_1015: MatrixOp4x4(cmdWords, false); break;
	case C6273_ICMD_DISPATCH_KIND_MTXOP_4x4_187:  MatrixOp4x4(cmdWords, true);  break;
	case C6273_ICMD_DISPATCH_KIND_MTXOP_3x3_1015: MatrixOp3x3(cmdWords, false); break;
	case C6273_ICMD_DISPATCH_KIND_MTXOP_3x3_187:  MatrixOp3x3(cmdWords, true);  break;
	case C6273_ICMD_DISPATCH_KIND_MTXOP_3x1_1015: MatrixOp3x1(cmdWords); break;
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
	case C6273_ICMD_DISPATCH_KIND_MTXCP_DS:
		// Dest -> SrcMtx（既存定義アドレスへの範囲コピー） 
		mReg->writeSourceMtx4x4(&mDest[0][0]);
		break;
 
	case C6273_ICMD_DISPATCH_KIND_MTXCP_DO:
		// Dest -> ObjMtx（既存定義アドレスへの範囲コピー） 
		mReg->writeObjectMtx(&mDest[0][0]);
		break;
 
	case C6273_ICMD_DISPATCH_KIND_MTXCP_DN:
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
 
	case C6273_ICMD_DISPATCH_KIND_MTXCP_DR:
		// Dest -> Result（MMIO同期。Result自体はTECopMtx内部の別変数） 
		memcpy(mResult, mDest, sizeof(mDest));
		break;
 
	case C6273_ICMD_DISPATCH_KIND_MTXCP_SR:
		// SrcMtx -> Result（MMIO同期） 
		mReg->readSourceMtx4x4(&mResult[0][0]);
		break;
 
	case C6273_ICMD_DISPATCH_KIND_MTXCP_RS:
		// Result -> SrcMtx（既存定義アドレスへの範囲コピー） 
		mReg->writeSourceMtx4x4(&mResult[0][0]);
		break;
 
	case C6273_ICMD_DISPATCH_KIND_MTXCP_DL1:
		// Dest(先頭からの範囲、1行目) -> Light1Vec（既存定義アドレスへの範囲コピー） 
		mReg->writeLight1Vec(mDest[0]);
		break;
 
	case C6273_ICMD_DISPATCH_KIND_MTXCP_DL2:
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
		(1 << 15),	// w=1 (1.0.15)
	};

	MTX4x4 objMtx;
	mReg->readObjectMtx(&objMtx[0][0]);

	// 演算 
	for (s32 i = 0; i < 4; i++) {
		s32 acc = 0;
		for (s32 j = 0; j < 4; j++) {
			acc += mCore->mul(objMtx[i][j], v[j]);
		}
		out[i] = (s32)(acc >> 15);
	}

	// 透視除算。W = 1.0（32768）なら値は変わらない
	// CAUTION: 逆数方式、1/Wの桁数（17.15）、丸めは、マニュアルに記述がない。
	//          1/Wは1.0.15に収まらないため、32bitの整数部を持たせて求め、x,y,zに掛ける。
	//          整数部と小数部の内訳は未確認で、17.15は仮置き。Cの除算なので丸めは0方向への切り捨て。
	//          TECopCoreにdivは作らない。
	s32 w = out[3];
	s32 r = 0;						// W <= 0 は 0（リジェクトの印）
	if (w > 0) {
		r = (1 << 30) / w;			// 1/W。W=1.0(32768)のとき32768。17.15形式
		for (s32 i = 0; i < 3; i++) {
			// 1.0.15 * 17.15 = 18.30 → >>15 で1.0.15。
			// 視点に近い頂点は 1/W が大きく、積が32bitを超えるので、64bitで計算する（>>15 のあとは32bitに収まる）。
			// 論理領域の外に出た頂点は、TEClipがリジェクトする 
			out[i] = (s32)(((s64)out[i] * r) >> 15);
		}
	}
	out[3] = r;						// Wではなく1/Wを返す
}

//--------------------------------------------------------------------------------------------------
// transformVertexDest
// Desc		: destination matrixによる頂点変換（Vertex test用）。透視除算はしない 
// Param	: 出力先（x,y,z） 
//			: 入力（x,y,z。1.0.15） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TECopMtx::transformVertexDest(VEC3 out, const VEC3 in)
{
	const s32 v[4] = { in[0], in[1], in[2], (1 << 15) };	// w=1 (1.0.15)

	for (s32 i = 0; i < 3; i++) {
		s32 acc = 0;
		for (s32 j = 0; j < 4; j++) {
			acc += mCore->mul(mDest[i][j], v[j]);
		}
		out[i] = (s16)(acc >> 15);
	}
}
//--------------------------------------------------------------------------------------------------
// transformNormal
// Desc		: 法線の変換（ビュー座標系へ）
// Param	: 出力先 
//			: 入力（モデル座標系の法線。1.0.15）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TECopMtx::transformNormal(VEC3 out, const VEC3 in)
{
	MTX3x3 normalMtx;
	mReg->readNormalMtx(&normalMtx[0][0]);

	for (s32 i = 0; i < 3; i++) {
		s32 acc = 0;
		for (s32 j = 0; j < 3; j++) {
			acc = mCore->add(acc, mCore->mul(normalMtx[i][j], in[j]));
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

