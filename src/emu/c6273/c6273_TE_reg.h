//--------------------------------------------------------------------------------------------------
// File		: c6273_TE_reg.h
// Desc		: AURORA TEレジスタ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_TE_REG_H__
#define	__C62EMU_C6273_TE_REG_H__

#include "common/types.h"

// TE register addressは0-255 
#define C6273_TE_REG_COUNT				(256)
 
// TE register address（Write/Read TE register (with address)用） 
#define C6273_TEADDR_OBJECTMTX_00		(2)
#define C6273_TEADDR_OBJECTMTX_01		(4)
#define C6273_TEADDR_OBJECTMTX_02		(12)
#define C6273_TEADDR_OBJECTMTX_03		(14)
#define C6273_TEADDR_OBJECTMTX_10		(16)
#define C6273_TEADDR_OBJECTMTX_11		(20)
#define C6273_TEADDR_OBJECTMTX_12		(22)
#define C6273_TEADDR_OBJECTMTX_13		(30)
#define C6273_TEADDR_OBJECTMTX_20		(32)
#define C6273_TEADDR_OBJECTMTX_21		(34)
#define C6273_TEADDR_OBJECTMTX_22		(38)
#define C6273_TEADDR_OBJECTMTX_23		(40)
#define C6273_TEADDR_OBJECTMTX_30		(48)
#define C6273_TEADDR_OBJECTMTX_31		(50)
#define C6273_TEADDR_OBJECTMTX_32		(52)
#define C6273_TEADDR_OBJECTMTX_33		(54)
#define C6273_TEADDR_NORMALMTX_00		(56)
#define C6273_TEADDR_NORMALMTX_01		(58)
#define C6273_TEADDR_NORMALMTX_02		(60)
#define C6273_TEADDR_NORMALMTX_10		(62)
#define C6273_TEADDR_NORMALMTX_11		(64)
#define C6273_TEADDR_NORMALMTX_12		(66)
#define C6273_TEADDR_NORMALMTX_20		(68)
#define C6273_TEADDR_NORMALMTX_21		(70)
#define C6273_TEADDR_NORMALMTX_22		(72)
#define C6273_TEADDR_WINCLIP_LEFT		(65)
#define C6273_TEADDR_WINCLIP_TOP		(67)
#define C6273_TEADDR_WINCLIP_RIGHT		(69)
#define C6273_TEADDR_WINCLIP_BOTTOM		(71)
#define C6273_TEADDR_MESHPAT			(73)
#define C6273_TEADDR_LIGHT1VEC_0		(74)
#define C6273_TEADDR_LIGHT1VEC_1		(76)
#define C6273_TEADDR_LIGHT1VEC_2		(78)
#define C6273_TEADDR_LIGHT2VEC_0		(80)
#define C6273_TEADDR_LIGHT2VEC_1		(82)
#define C6273_TEADDR_LIGHT2VEC_2		(84)
#define C6273_TEADDR_WINSCALE_X			(75)
#define C6273_TEADDR_WINTRANS_X			(77)
#define C6273_TEADDR_WINSCALE_Y			(79)
#define C6273_TEADDR_WINTRANS_Y			(81)
#define C6273_TEADDR_UOFFSET			(86)
#define C6273_TEADDR_VOFFSET			(88)
#define C6273_TEADDR_DEFCOLOR			(90)
#define C6273_TEADDR_AMBIENT_COEF		(55)
#define C6273_TEADDR_DIFFUSE_COEF1		(57)
#define C6273_TEADDR_DIFFUSE_COEF2		(59)
#define C6273_TEADDR_SPECULAR_COEF1		(61)
#define C6273_TEADDR_SPECULAR_COEF2		(63)
#define C6273_TEADDR_SRCMTX_00			(97)
#define C6273_TEADDR_SRCMTX_01			(99)
#define C6273_TEADDR_SRCMTX_02			(101)
#define C6273_TEADDR_SRCMTX_03			(103)
#define C6273_TEADDR_SRCMTX_10			(105)
#define C6273_TEADDR_SRCMTX_11			(107)
#define C6273_TEADDR_SRCMTX_12			(109)
#define C6273_TEADDR_SRCMTX_13			(111)
#define C6273_TEADDR_SRCMTX_20			(113)
#define C6273_TEADDR_SRCMTX_21			(115)
#define C6273_TEADDR_SRCMTX_22			(117)
#define C6273_TEADDR_SRCMTX_23			(119)
#define C6273_TEADDR_SRCMTX_30			(121)
#define C6273_TEADDR_SRCMTX_31			(123)
#define C6273_TEADDR_SRCMTX_32			(125)
#define C6273_TEADDR_SRCMTX_33			(127)

// with addressでは書き込み不可（Read TE registerでのみ読み出し可）
#define C6273_TEADDR_CTRLREG			(255)

// TE control register
#define C6273_TE_CR_RJM					(1 << 9)	// Reject mode
#define C6273_TE_CR_MSH					(1 << 8)	// Mesh disable
#define C6273_TE_CR_TTST0				(0 << 6)	// TE test (CAUTION: 0固定。0以外は設定しない)
#define C6273_TE_CR_TTST1				(1 << 6)	// TE test (CAUTION: 使用禁止)
#define C6273_TE_CR_TTST2				(2 << 6)	// TE test (CAUTION: 使用禁止)
#define C6273_TE_CR_TTST3				(3 << 6)	// TE test (CAUTION: 使用禁止)
#define C6273_TE_CR_LTEN				(1 << 5)	// Light Enable
#define C6273_TE_CR_SPEN				(1 << 4)	// Specular Enable
#define C6273_TE_CR_SOVF				(1 << 3)	// Skip overflow check（TEの頂点変換が速くなり、ラスタライザが論理領域のチェックを省く）
#define C6273_TE_CR_BCE					(1 << 2)	// Backface Cull Enable
#define C6273_TE_CR_NNF					(1 << 1)	// Negative Normal Flip
#define C6273_TE_CR_ICM					(1 << 0)	// I-C Mode 

namespace c62emu {
namespace c6273 {

class TERegister {
public:
	TERegister();
	virtual ~TERegister();

	void setReg(u8 addr, u16 value);
	u16 getReg(u8 addr);

	// object matrix register
	void writeObjectMtx(s16 *m);
	void readObjectMtx(s16 *out);

	// normal matrix register
	void writeNormalMtx(s16 *m);
	void readNormalMtx(s16 *out);

	// source matrix register
	void writeSourceMtx4x4(s16 *m);
	void writeSourceMtx6(s16 *m);
	void readSourceMtx4x4(s16 *out);
	void readSourceMtx6(s16 *out);

	// light1/light2 vector register
	void writeLight1Vec(s16 *v);
	void writeLight2Vec(s16 *v);
	void readLight1Vec(s16 *out);
	void readLight2Vec(s16 *out);

	// light cofficient register
	void writeLightCoef(s16 *v);
	void readLightCoef(s16 *out);

	// window clip register
	void writeWindowClip(s16 *v);	
	void readWindowClip(s16 *out);	

	// window scaling register
	void writeWindowScaling(s16 *v);	
	void readWindowScaling(s16 *out);	

	// mesh pattern register
	void writeMeshPattern(u16 pat);
	u16 readMeshPattern();

	// uv offset register
	void writeUVOffset(s16 *uv);
	void readUVOffset(s16 *out);

	// default color register
	void writeDefaultColor(u16 color);
	u16 readDefaultColor();

	// control register
	void writeControl(u16 cr);
	u16 readControl();

private:
	s16	mObjectMtx[16];	// 4x4
	s16	mNormalMtx[9];	// 3x3
	s16	mSourceMtx[16];	// 4x4
	s16	mLight1Vec[3];
	s16	mLight2Vec[3];
	s16	mLightCoef[5];	// ambient, diffuse1, diffuse2, specular1, specular2
	s16	mWinClip[4];	// left, top, right, bottom
	s16	mWinScale[4];	// scaleX, transX, scaleY, transY
	s16	mMeshPat;
	s16	mUVOffset[2];
	s16	mDefaultColor;
	s16	mTEControl;
	s16	*mAddrTable[256];
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_TE_REG_H__

