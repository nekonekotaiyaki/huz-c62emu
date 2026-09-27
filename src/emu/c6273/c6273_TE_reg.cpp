//--------------------------------------------------------------------------------------------------
// File		: c6273_TE_reg.cpp
// Desc		: AURORA TEレジスタ 
//--------------------------------------------------------------------------------------------------
#include "c6273_TE_reg.h"
#include <string.h>

namespace c62emu {
namespace c6273 {


//--------------------------------------------------------------------------------------------------
// TERegister
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
TERegister::TERegister()
{
	// アドレスをマッピングする 
	memset(mAddrTable, 0, sizeof(mAddrTable));
	mAddrTable[C6273_TEADDR_OBJECTMTX_00] = &mObjectMtx[0];
	mAddrTable[C6273_TEADDR_OBJECTMTX_01] = &mObjectMtx[1];
	mAddrTable[C6273_TEADDR_OBJECTMTX_02] = &mObjectMtx[2];
	mAddrTable[C6273_TEADDR_OBJECTMTX_03] = &mObjectMtx[3];
	mAddrTable[C6273_TEADDR_OBJECTMTX_10] = &mObjectMtx[4];
	mAddrTable[C6273_TEADDR_OBJECTMTX_11] = &mObjectMtx[5];
	mAddrTable[C6273_TEADDR_OBJECTMTX_12] = &mObjectMtx[6];
	mAddrTable[C6273_TEADDR_OBJECTMTX_13] = &mObjectMtx[7];
	mAddrTable[C6273_TEADDR_OBJECTMTX_20] = &mObjectMtx[8];
	mAddrTable[C6273_TEADDR_OBJECTMTX_21] = &mObjectMtx[9];
	mAddrTable[C6273_TEADDR_OBJECTMTX_22] = &mObjectMtx[10];
	mAddrTable[C6273_TEADDR_OBJECTMTX_23] = &mObjectMtx[11];
	mAddrTable[C6273_TEADDR_OBJECTMTX_30] = &mObjectMtx[12];
	mAddrTable[C6273_TEADDR_OBJECTMTX_31] = &mObjectMtx[13];
	mAddrTable[C6273_TEADDR_OBJECTMTX_32] = &mObjectMtx[14];
	mAddrTable[C6273_TEADDR_OBJECTMTX_33] = &mObjectMtx[15];
 
	mAddrTable[C6273_TEADDR_NORMALMTX_00] = &mNormalMtx[0];
	mAddrTable[C6273_TEADDR_NORMALMTX_01] = &mNormalMtx[1];
	mAddrTable[C6273_TEADDR_NORMALMTX_02] = &mNormalMtx[2];
	mAddrTable[C6273_TEADDR_NORMALMTX_10] = &mNormalMtx[3];
	mAddrTable[C6273_TEADDR_NORMALMTX_11] = &mNormalMtx[4];
	mAddrTable[C6273_TEADDR_NORMALMTX_12] = &mNormalMtx[5];
	mAddrTable[C6273_TEADDR_NORMALMTX_20] = &mNormalMtx[6];
	mAddrTable[C6273_TEADDR_NORMALMTX_21] = &mNormalMtx[7];
	mAddrTable[C6273_TEADDR_NORMALMTX_22] = &mNormalMtx[8];
 
	mAddrTable[C6273_TEADDR_SRCMTX_00] = &mSourceMtx[0];
	mAddrTable[C6273_TEADDR_SRCMTX_01] = &mSourceMtx[1];
	mAddrTable[C6273_TEADDR_SRCMTX_02] = &mSourceMtx[2];
	mAddrTable[C6273_TEADDR_SRCMTX_03] = &mSourceMtx[3];
	mAddrTable[C6273_TEADDR_SRCMTX_10] = &mSourceMtx[4];
	mAddrTable[C6273_TEADDR_SRCMTX_11] = &mSourceMtx[5];
	mAddrTable[C6273_TEADDR_SRCMTX_12] = &mSourceMtx[6];
	mAddrTable[C6273_TEADDR_SRCMTX_13] = &mSourceMtx[7];
	mAddrTable[C6273_TEADDR_SRCMTX_20] = &mSourceMtx[8];
	mAddrTable[C6273_TEADDR_SRCMTX_21] = &mSourceMtx[9];
	mAddrTable[C6273_TEADDR_SRCMTX_22] = &mSourceMtx[10];
	mAddrTable[C6273_TEADDR_SRCMTX_23] = &mSourceMtx[11];
	mAddrTable[C6273_TEADDR_SRCMTX_30] = &mSourceMtx[12];
	mAddrTable[C6273_TEADDR_SRCMTX_31] = &mSourceMtx[13];
	mAddrTable[C6273_TEADDR_SRCMTX_32] = &mSourceMtx[14];
	mAddrTable[C6273_TEADDR_SRCMTX_33] = &mSourceMtx[15];
 
	mAddrTable[C6273_TEADDR_LIGHT1VEC_0] = &mLight1Vec[0];
	mAddrTable[C6273_TEADDR_LIGHT1VEC_1] = &mLight1Vec[1];
	mAddrTable[C6273_TEADDR_LIGHT1VEC_2] = &mLight1Vec[2];
	mAddrTable[C6273_TEADDR_LIGHT2VEC_0] = &mLight2Vec[0];
	mAddrTable[C6273_TEADDR_LIGHT2VEC_1] = &mLight2Vec[1];
	mAddrTable[C6273_TEADDR_LIGHT2VEC_2] = &mLight2Vec[2];
 
	mAddrTable[C6273_TEADDR_AMBIENT_COEF] = &mLightCoef[0];
	mAddrTable[C6273_TEADDR_DIFFUSE_COEF1] = &mLightCoef[1];
	mAddrTable[C6273_TEADDR_DIFFUSE_COEF2] = &mLightCoef[2];
	mAddrTable[C6273_TEADDR_SPECULAR_COEF1] = &mLightCoef[3];
	mAddrTable[C6273_TEADDR_SPECULAR_COEF2] = &mLightCoef[4];
 
	mAddrTable[C6273_TEADDR_WINCLIP_LEFT] = &mWinClip[0];
	mAddrTable[C6273_TEADDR_WINCLIP_TOP] = &mWinClip[1];
	mAddrTable[C6273_TEADDR_WINCLIP_RIGHT] = &mWinClip[2];
	mAddrTable[C6273_TEADDR_WINCLIP_BOTTOM] = &mWinClip[3];
 
	mAddrTable[C6273_TEADDR_WINSCALE_X] = &mWinScale[0];
	mAddrTable[C6273_TEADDR_WINTRANS_X] = &mWinScale[1];
	mAddrTable[C6273_TEADDR_WINSCALE_Y] = &mWinScale[2];
	mAddrTable[C6273_TEADDR_WINTRANS_Y] = &mWinScale[3];
 
	mAddrTable[C6273_TEADDR_MESHPAT] = &mMeshPat;
	mAddrTable[C6273_TEADDR_UOFFSET] = &mUVOffset[0];
	mAddrTable[C6273_TEADDR_VOFFSET] = &mUVOffset[1];
	mAddrTable[C6273_TEADDR_DEFCOLOR] = &mDefaultColor;
	mAddrTable[C6273_TEADDR_CTRLREG] = &mTEControl;
}
//--------------------------------------------------------------------------------------------------
// ~TETegister
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
TERegister::~TERegister()
{
}
//--------------------------------------------------------------------------------------------------
// setReg
// Desc		: アドレス指定して単体書き込み 
// Param	: アドレス 
//			: 値 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TERegister::setReg(u8 addr, u16 value)
{
	if (mAddrTable[addr]) {
		*mAddrTable[addr] = (s16)value;
	}
}
//--------------------------------------------------------------------------------------------------
// getReg
// Desc		: アドレス指定して単体読み出し 
// Param	: アドレス 
// Return	: 値 
//--------------------------------------------------------------------------------------------------
u16 TERegister::getReg(u8 addr)
{
	if (mAddrTable[addr]) {
		return ((u16)*mAddrTable[addr]);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// 直接書き込み・読み込み 
//--------------------------------------------------------------------------------------------------
void TERegister::writeObjectMtx(s16 *m) { memcpy(mObjectMtx, m, sizeof(s16)*16); }
void TERegister::readObjectMtx(s16 *out) { memcpy(out, mObjectMtx, sizeof(s16)*16); }
void TERegister::writeNormalMtx(s16 *m) { memcpy(mNormalMtx, m, sizeof(s16)*9); }
void TERegister::readNormalMtx(s16 *out) { memcpy(out, mNormalMtx, sizeof(s16)*9); }
void TERegister::writeSourceMtx4x4(s16 *m) { memcpy(mSourceMtx, m, sizeof(s16)*16); }
void TERegister::writeSourceMtx6(s16 *m) { memcpy(mSourceMtx, m, sizeof(s16)*6); }
void TERegister::readSourceMtx4x4(s16 *out) { memcpy(out, mSourceMtx, sizeof(s16)*16); }
void TERegister::readSourceMtx6(s16 *out) { memcpy(out, mSourceMtx, sizeof(s16)*6); }
void TERegister::writeLight1Vec(s16 *v) { memcpy(mLight1Vec, v, sizeof(s16)*3); }
void TERegister::writeLight2Vec(s16 *v) { memcpy(mLight2Vec, v, sizeof(s16)*3); }
void TERegister::readLight1Vec(s16 *out) { memcpy(out, mLight1Vec, sizeof(s16)*3); }
void TERegister::readLight2Vec(s16 *out) { memcpy(out, mLight2Vec, sizeof(s16)*3); }
void TERegister::writeLightCoef(s16 *v) { memcpy(mLightCoef, v, sizeof(s16)*5); }
void TERegister::readLightCoef(s16 *out) { memcpy(out, mLightCoef, sizeof(s16)*5); }
void TERegister::writeWindowClip(s16 *v) { memcpy(mWinClip, v, sizeof(s16)*4); }
void TERegister::readWindowClip(s16 *out) { memcpy(out, mWinClip, sizeof(s16)*4); }
void TERegister::writeWindowScaling(s16 *v){ memcpy(mWinScale, v, sizeof(s16)*4); }
void TERegister::readWindowScaling(s16 *out) { memcpy(out, mWinScale, sizeof(s16)*4); }
void TERegister::writeMeshPattern(u16 pat) { mMeshPat = pat; }
u16 TERegister::readMeshPattern() { return (mMeshPat); }
void TERegister::writeUVOffset(s16 *uv) { memcpy(mUVOffset, uv, sizeof(s16)*2); }
void TERegister::readUVOffset(s16 *out) { memcpy(out, mUVOffset, sizeof(s16)*2); }
void TERegister::writeDefaultColor(u16 color) { mDefaultColor = color; }
u16 TERegister::readDefaultColor() { return (mDefaultColor); }
void TERegister::writeControl(u16 cr) { mTEControl = cr; }
u16 TERegister::readControl() { return (mTEControl); }

}	// c6273
}	// c62emu

