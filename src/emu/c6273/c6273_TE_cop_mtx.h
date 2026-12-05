//--------------------------------------------------------------------------------------------------
// File		: c6273_TE_cop_mtx.h
// Desc		: AURORA TE 行列演算ユニット（コプロセッサ上位層）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_TE_COP_MTX_H__
#define	__C62EMU_C6273_TE_COP_MTX_H__

#include "common/types.h"
#include "c6273_TE_reg.h"
#include "c6273_TE_cop_core.h"

namespace c62emu {
namespace c6273 {

// 配列型（TE内部用）
typedef s16	VEC3[3];
typedef s32	VEC4[4];
typedef s16	MTX3x3[3][3];
typedef s16	MTX4x4[4][4];

// MtxOp、MtxCopyのみ 
class TECopMtx {
public:
	TECopMtx(TERegister *r, TECopCore *core);
	virtual ~TECopMtx();
	
	// コマンド公開用 
	void matrixOp(u8 kind, const s16 *cmdWords);
	void matrixCopy(u8 kind);

	// result matrix（Result register[0..15]へ渡す内容）
	const s16 *result() const { return (&mResult[0][0]); }

	// TE内部用（コマンド非公開）
	// Mtx4x4 x VEC4 を行う 
	void transformVertex(VEC4 out, const VEC3 in);

	// Mtx4x4（destination matrix） x VEC4 を行う。透視除算はしない（Vertex test用） 
	void transformVertexDest(VEC3 out, const VEC3 in);

	// Normal Matrix(3x3) x VEC3 を行う（結果は1.0.15）
	void transformNormal(VEC3 out, const VEC3 in);

private:
	void MatrixOp4x4(const s16 *cmdWords, bool is187);
	void MatrixOp3x3(const s16 *cmdWords, bool is187);
	void MatrixOp3x1(const s16 *cmdWords);

	TERegister	*mReg;
	TECopCore	*mCore;
	MTX4x4	mDest;		// destination matrix
	MTX4x4	mResult;	// result matrix. （CPUのMMIOのミラー）
};


}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_TE_COP_MTX_H__
