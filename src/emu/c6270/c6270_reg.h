//--------------------------------------------------------------------------------------------------
// File		: c6270_reg.h
// Desc		: 7UP レジスタ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6270_REG_H__
#define	__C62EMU_C6270_REG_H__

#include "common/types.h"

// 内部レジスタ 
#define	C6270_REG_MAWR			(0x00)		// メモリアドレスライトレジスタ 
#define	C6270_REG_MARR			(0x01)		// メモリアドレスリードレジスタ 
#define	C6270_REG_VWR			(0x02)		// VRAMデータライトレジスタ 
#define	C6270_REG_VRR			(0x02)		// VRAMデータリードレジスタ 
#define	C6270_REG_CR			(0x05)		// コントロールレジスタ 
#define	C6270_REG_RCR			(0x06)		// ラスタ検出レジスタ 
#define	C6270_REG_BXR			(0x07)		// BGXスクロールジスタ 
#define	C6270_REG_BYR			(0x08)		// BGYスクロールレジスタ 
#define	C6270_REG_MWR			(0x09)		// メモリ幅レジスタ 
#define	C6270_REG_HSR			(0x0a)		// 水平同期レジスタ 
#define	C6270_REG_HDR			(0x0b)		// 水平表示レジスタ 
#define	C6270_REG_VPR			(0x0c)		// 垂直同期レジスタ 
#define	C6270_REG_VDR			(0x0d)		// 垂直表示レジスタ 
#define	C6270_REG_VCR			(0x0e)		// 垂直表示エンド位置レジスタ 
#define	C6270_REG_DCR			(0x0f)		// DMAコントロールレジスタ 
#define	C6270_REG_SOUR			(0x10)		// DMAソースアドレスレジスタ 
#define	C6270_REG_DESR			(0x11)		// DMAデスティネーションアドレスレジスタ 
#define	C6270_REG_LENR			(0x12)		// DMAブロック長レジスタ 
#define	C6270_REG_DDSSR			(0x13)		// DMA VRAM-SATBソースアドレスレジスタ 

// ステータスレジスタマスク 
#define	C6270_SR_MASK_CR		(1 << 0)	// 衝突検出 
#define	C6270_SR_MASK_OR		(1 << 1)	// オーバー検出 
#define	C6270_SR_MASK_RR		(1 << 2)	// ラスタ検出 
#define	C6270_SR_MASK_DS		(1 << 3)	// DMA転送終了検出（VRAM-SATB間） 
#define	C6270_SR_MASK_DV		(1 << 4)	// DMA転送終了検出（VRAM-VRAM間） 
#define	C6270_SR_MASK_VD		(1 << 5)	// 垂直帰線期間検出 
#define	C6270_SR_MASK_BSY		(1 << 6)	// CPUからみてVRAMアクセス中かどうか 
#define	C6270_SR_MASK_FLAGS		(0x3f)		// 割り込み要因のフラグ（SRを読むとクリアされる。BSYは含まない）

// コントロールレジスタ 
#define	C6270_CR_MASK_IE		(0x000f)	// 割り込み許可 
#define	C6270_CR_MASK_EX		(0x0030)	// 外部同期 =常に0
#define	C6270_CR_MASK_SB		(0x0040)	// スプライトブランキング 
#define	C6270_CR_MASK_BB		(0x0080)	// バックグラウンドブランキング 
#define	C6270_CR_MASK_TE		(0x0300)	// DISP表示選択 =常に0
#define	C6270_CR_MASK_DR		(0x0400)	// ダイナミックRAMリフレッシュ =常に0
#define	C6270_CR_MASK_IW		(0x1800)	// CPU-VRAMアクセスのアドレスインクリメント幅
#define	C6270_CR_IE_MASK_CC		(0x0001)	// 割り込み許可ビット：衝突検出 
#define	C6270_CR_IE_MASK_OC		(0x0002)	// 割り込み許可ビット：オーバー検出 
#define	C6270_CR_IE_MASK_RC		(0x0004)	// 割り込み許可ビット：ラスター検出 
#define	C6270_CR_IE_MASK_VC		(0x0008)	// 割り込み許可ビット：垂直帰線期間検出 

// DMAコントロールレジスタ 
#define	C6270_DCR_MASK_DSC		(1 << 0)	// VRAM-SATB間転送終了割り込み許可 
#define	C6270_DCR_MASK_DVC		(1 << 1)	// VRAM-VRAM間転送終了割り込み許可 
#define	C6270_DCR_MASK_SID		(1 << 2)	// ソースアドレスINC/DEC
#define	C6270_DCR_MASK_DID		(1 << 3)	// デスティネーションアドレスINC/DEC
#define	C6270_DCR_MASK_DSR		(1 << 4)	// VRAM-SATB間転送自動繰り返し  

// メモリ幅レジスタ 
#define	C6270_MWR_MASK_VM		(0x0003)	// VRAMドット幅 
#define	C6270_MWR_MASK_SM		(0x000c)	// スプライトドット幅 
#define	C6270_MWR_MASK_SCREEN	(0x0070)	// スクリーンドット幅 
#define	C6270_MWR_MASK_CM		(0x0080)	// CGモード 
#define	C6270_MWR_VM_00			(0)			// 1ドットずつ 
#define	C6270_MWR_VM_01_2DOT	(1)			// 2ドットずつ 
#define	C6270_MWR_VM_10_2DOT	(2)			// 2ドットずつ 
#define	C6270_MWR_VM_11			(3)			// 4ドットずつ 
#define	C6270_MWR_SM_00			(0)			// 1ドット2色 1ドットずつ 
#define	C6270_MWR_SM_01			(1)			// 2ドット4色 同時に2ドット 
#define	C6270_MWR_SM_10			(2)			// 2ドット4色 1ドットずつ 
#define	C6270_MWR_SM_11			(3)			// 4ドット16色 同時に2ドット 
#define	C6270_MWR_VM_1DOT		(C6270_MWR_VM_00)
#define	C6270_MWR_VM_4DOT		(C6270_MWR_VM_11)
#define	C6270_MWR_SM_1DOT		(C6270_MWR_SM_00)
#define	C6270_MWR_SM_2DOT		(C6270_MWR_SM_01)
#define	C6270_MWR_SM_4DOT		(C6270_MWR_SM_11)

// スクロールレジスタ  
#define	C6270_BXR_MASK			(0x3ff)		// 水平スクロールフィールドマスク 
#define	C6270_BYR_MASK			(0x1ff)		// 垂直スクロールフィールドマスク 

namespace c62emu {
namespace c6270 {

class Register {
public:
	Register() { }
	virtual ~Register() { }
	
	inline u16 *get() {
		return (&mReg[0]);
	}

	inline void setReg(u8 no, u16 value) {
		mReg[no] = value;
	}
	inline u16 getReg(u8 no) {
		return (mReg[no]);
	}

	// AR
	inline void writeAddressReg(u16 addr) {
		mAddressReg = addr & 0x1f;
	}
	inline u16 readAddressReg() {
		return (mAddressReg);
	}

	// SR
	inline void clearSR() {
		mStatusReg = 0;
	}
	inline u16 readStatusReg() {
		return (mStatusReg);
	}
	inline void SET_SR_CR() {
		mStatusReg = (mStatusReg & ~C6270_SR_MASK_CR) | C6270_SR_MASK_CR;
	}
	inline void SET_SR_OR() {
		mStatusReg = (mStatusReg & ~C6270_SR_MASK_OR) | C6270_SR_MASK_OR;
	}
	inline void SET_SR_RR() {
		mStatusReg = (mStatusReg & ~C6270_SR_MASK_RR) | C6270_SR_MASK_RR;
	}
	inline void SET_SR_DS() {
		mStatusReg = (mStatusReg & ~C6270_SR_MASK_DS) | C6270_SR_MASK_DS;
	}
	inline void SET_SR_DV() {
		mStatusReg = (mStatusReg & ~C6270_SR_MASK_DV) | C6270_SR_MASK_DV;
	}
	inline void SET_SR_VD() {
		mStatusReg = (mStatusReg & ~C6270_SR_MASK_VD) | C6270_SR_MASK_VD;
	}
	inline void SET_SR_BSY() {
		mStatusReg = (mStatusReg & ~C6270_SR_MASK_BSY) | C6270_SR_MASK_BSY;
	}
	inline void RESET_SR_BSY() {
		mStatusReg = (mStatusReg & ~C6270_SR_MASK_BSY);
	}
	// SRを読んだとき、割り込み要因のフラグをクリアする（BSYは状態そのものなので残す）
	inline void CLR_SR_FLAGS() {
		mStatusReg &= ~C6270_SR_MASK_FLAGS;
	}

	// 割り込み出力。フラグは許可に関係なく立ち、許可ビットは出力だけに効く。
	// フラグ（SR）と許可の対応: CR=CC(CRのbit0)、OR=OC(bit1)、RR=RC(bit2)、VD=VC(bit3)、DS=DSC(DCRのbit0)、DV=DVC(bit1)
	inline bool isIrqActive() {
		u16 ie = mReg[C6270_REG_CR] & C6270_CR_MASK_IE;
		u16 dcr = mReg[C6270_REG_DCR];
		u16 enable = (u16)((ie & 0x07) | (((ie >> 3) & 1) << 5) | ((dcr & 0x03) << 3));
		return (((mStatusReg & enable) & C6270_SR_MASK_FLAGS) != 0);
	}

private:
	u16	mReg[0x14];
	u16	mAddressReg;
	u16	mStatusReg;
};

}	// c6270
}	// c62emu

#endif	// __C62EMU_C6270_REG_H__

