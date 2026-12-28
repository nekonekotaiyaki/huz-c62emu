//--------------------------------------------------------------------------------------------------
// File		: c6272_reg.h
// Desc		: KING レジスタ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6272_REG_H__
#define	__C62EMU_C6272_REG_H__

#include "common/types.h"

// 内部レジスタ 
#define	C6272_REG_SCSI_ODATA		(0x00)	// SCSI アウトプットデータ 
#define	C6272_REG_SCSI_CDATA		(0x00)	// SCSI カレントデータ 
#define	C6272_REG_SCSI_ICMD			(0x01)	// SCSI イニシエータコマンド 
#define	C6272_REG_SCSI_MODE			(0x02)	// SCSI モード 
#define	C6272_REG_SCSI_TCMD			(0x03)	// SCSI ターゲットコマンド 
#define	C6272_REG_SCSI_CBSTAT		(0x04)	// SCSI カレントバスステータス 
#define	C6272_REG_SCSI_DMASEND		(0x05)	// SCSI スタートDMAセンド 
#define	C6272_REG_SCSI_BUSSTAT		(0x05)	// SCSI バス＆ステータス 
#define	C6272_REG_SCSI_IDATA		(0x06)	// SCSI インプットデータ 
#define	C6272_REG_SCSI_DMARCV		(0x07)	// SCSI イニシエータ受信 
#define	C6272_REG_SCSI_IRQRESET		(0x07)	// SCSI リセット割り込み 
#define	C6272_REG_SCSI_SUBCTRL		(0x08)	// SCSI サブコード制御 
#define	C6272_REG_SCSI_SUBDATA		(0x08)	// SCSI サブコードデータ  
#define	C6272_REG_SCSI_DMASTART		(0x09)	// SCSI DMAスタートアドレス 
#define	C6272_REG_SCSI_DMACNT		(0x0a)	// SCSI DMAバイトカウント 
#define	C6272_REG_SCSI_DMACR		(0x0b)	// SCSI DMA制御 
#define	C6272_REG_KRAM_ARR			(0x0c)	// CPU-KRAM リードアドレス 
#define	C6272_REG_KRAM_CARR			(0x0c)	// CPU-KRAM カレントリードアドレス 
#define	C6272_REG_KRAM_AWR			(0x0d)	// CPU-KRAM ライトアドレス 
#define	C6272_REG_KRAM_CAWR			(0x0d)	// CPU-KRAM カレントライトアドレス 
#define	C6272_REG_KRAM_DATA			(0x0e)	// CPU-KRAM R/Wデータ 
#define	C6272_REG_KRAM_PAGE			(0x0f)	// KRAM ページ設定 
#define	C6272_REG_BG_MODE			(0x10)	// BG モード 
#define	C6272_REG_BG_PRI			(0x12)	// BG プライオリティ 
#define	C6272_REG_BG_MPAR			(0x13)	// BG マイクロプログラムロードアドレス 
#define	C6272_REG_BG_MPDR			(0x14)	// BG マイクロプログラムデータ 
#define	C6272_REG_BG_MPCR			(0x15)	// BG マイクロプログラム制御  
#define	C6272_REG_BG_SSCR			(0x16)	// BG 副画面円筒表示 
#define	C6272_REG_BG_BAT0			(0x20)	// BG0 主画面BAT  
#define	C6272_REG_BG_CG0			(0x21)	// BG0 主画面CG  
#define	C6272_REG_BG_SBAT0			(0x22)	// BG0 副画面BAT  
#define	C6272_REG_BG_SCG0			(0x23)	// BG0 副画面CG  
#define	C6272_REG_BG_BAT1			(0x24)	// BG1 主画面BAT  
#define	C6272_REG_BG_CG1			(0x25)	// BG1 主画面CG  
#define	C6272_REG_BG_BAT2			(0x28)	// BG2 主画面BAT  
#define	C6272_REG_BG_CG2			(0x29)	// BG2 主画面CG  
#define	C6272_REG_BG_BAT3			(0x2a)	// BG3 主画面BAT  
#define	C6272_REG_BG_CG3			(0x2b)	// BG3 主画面CG  
#define	C6272_REG_BG_SIZE0			(0x2c)	// BG0 サイズ 
#define	C6272_REG_BG_SIZE1			(0x2d)	// BG1 サイズ 
#define	C6272_REG_BG_SIZE2			(0x2e)	// BG2 サイズ 
#define	C6272_REG_BG_SIZE3			(0x2f)	// BG3 サイズ 
#define	C6272_REG_BG_BSX0			(0x30)	// BG0 水平スクロール 
#define	C6272_REG_BG_BSY0			(0x31)	// BG0 垂直スクロール 
#define	C6272_REG_BG_BSX1			(0x32)	// BG1 水平スクロール 
#define	C6272_REG_BG_BSY1			(0x33)	// BG1 垂直スクロール 
#define	C6272_REG_BG_BSX2			(0x34)	// BG2 水平スクロール 
#define	C6272_REG_BG_BSY2			(0x35)	// BG2 垂直スクロール 
#define	C6272_REG_BG_BSX3			(0x36)	// BG3 水平スクロール 
#define	C6272_REG_BG_BSY3			(0x37)	// BG3 垂直スクロール 
#define	C6272_REG_BG_AFINA			(0x38)	// アフィン係数 A
#define	C6272_REG_BG_AFINB			(0x39)	// アフィン係数 B
#define	C6272_REG_BG_AFINC			(0x3a)	// アフィン係数 C
#define	C6272_REG_BG_AFIND			(0x3b)	// アフィン係数 D
#define	C6272_REG_BG_AFINX0			(0x3c)	// アフィン中心 X0
#define	C6272_REG_BG_AFINY0			(0x3d)	// アフィン中心 Y0
#define	C6272_REG_KR_CR				(0x40)	// KR 転送制御 
#define	C6272_REG_KR_TSA			(0x41)	// KR 転送データ開始アドレス 
#define	C6272_REG_KR_TSR			(0x42)	// KR 転送データ開始ラスター 
#define	C6272_REG_KR_LEN			(0x43)	// KR 転送ブロック数 
#define	C6272_REG_KR_RASTER			(0x44)	// ラスター監視（書き込み専用） 
#define	C6272_REG_KS_MODE			(0x50)	// KS 再生モード 
#define	C6272_REG_KS_CR0			(0x51)	// KS 転送制御#0
#define	C6272_REG_KS_CR1			(0x52)	// KS 転送制御#1
#define	C6272_REG_KS_STAT			(0x53)	// KS ステータス 
#define	C6272_REG_KS_START0			(0x58)	// KS スタートアドレス#0 
#define	C6272_REG_KS_END0			(0x59)	// KS エンドアドレス#0 
#define	C6272_REG_KS_HALF0			(0x5a)	// KS ハーフアドレス#0 
#define	C6272_REG_KS_START1			(0x5c)	// KS スタートアドレス#1 
#define	C6272_REG_KS_END1			(0x5d)	// KS エンドアドレス#1 
#define	C6272_REG_KS_HALF1			(0x5e)	// KS ハーフアドレス#1 
#define	C6272_REG_KRAM_MODE			(0x61)	// KRAM モード設定 

// KRAM PAGE
#define	C6272_KRAM_PAGE_SCP			(1 << 0)	// SCSI 転送ページ 
#define	C6272_KRAM_PAGE_BGP			(1 << 4)	// BG 転送ページ 
#define	C6272_KRAM_PAGE_SOP			(1 << 8)	// HuC6230 転送ページ 
#define	C6272_KRAM_PAGE_RAP			(1 << 12)	// HuC6271 転送ページ 

// BG PRI (REG.12) のビット
#define	C6272_BG_PRI_RSW			(1 << 12)	// BG0 回転 

// BG MPCR (REG.15) のビット
#define	C6272_BG_MPCR_MPSW			(1 << 0)	// マイクロプログラム有効 

// SCSI ICMD (REG.01)
#define	C6272_SCSI_ICMD_RST			(1 << 7)	// ASSERT -RST
#define	C6272_SCSI_ICMD_ACK			(1 << 4)	// ASSERT -ACK
#define	C6272_SCSI_ICMD_SEL			(1 << 2)	// ASSERT -SEL
#define	C6272_SCSI_ICMD_ATN			(1 << 1)	// ASSERT -ATN
#define	C6272_SCSI_ICMD_DBUS		(1 << 0)	// ASSERT DATA BUS 

// SCSI MODE (REG.02)
#define	C6272_SCSI_MODE_DMA			(1 << 1)	// DMA MODE 
#define	C6272_SCSI_MODE_SDMA		(1 << 0)	// S.DMA（シーケンシャルDMA。-ACK を強制ネゲート）

// SCSI TCMD (REG.03)。バスのフェーズ（MSG, C/D, I/O）と同じ並び 
#define	C6272_SCSI_TCMD_MSG			(1 << 2)	// ASSERT -MSG
#define	C6272_SCSI_TCMD_CD			(1 << 1)	// ASSERT -C/D
#define	C6272_SCSI_TCMD_IO			(1 << 0)	// ASSERT -I/O
#define	C6272_SCSI_TCMD_MASK		(0x7)

// SCSI CBSTAT (REG.04)。ステータスレジスタ D16-D23 と同じ 
#define	C6272_SCSI_CBSTAT_RST		(1 << 7)
#define	C6272_SCSI_CBSTAT_BSY		(1 << 6)
#define	C6272_SCSI_CBSTAT_REQ		(1 << 5)
#define	C6272_SCSI_CBSTAT_MSG		(1 << 4)
#define	C6272_SCSI_CBSTAT_CD		(1 << 3)
#define	C6272_SCSI_CBSTAT_IO		(1 << 2)
#define	C6272_SCSI_CBSTAT_SEL		(1 << 1)
#define	C6272_SCSI_CBSTAT_PHASE_SHIFT	(2)		// MSG:C/D:I/O を TCMD と同じ並びで取り出すシフト量 

// SCSI BUS&STATUS (REG.05 READ)
#define	C6272_SCSI_BUSSTAT_DMAREQ	(1 << 6)	// DMA REQUEST 
#define	C6272_SCSI_BUSSTAT_IRQ		(1 << 4)	// INT REQ ACT 
#define	C6272_SCSI_BUSSTAT_PHASE	(1 << 3)	// PHASE MATCH 
#define	C6272_SCSI_BUSSTAT_ATN		(1 << 1)	// ATN 
#define	C6272_SCSI_BUSSTAT_ACK		(1 << 0)	// ACK 

// SCSI DMACR (REG.0B WRITE)
#define	C6272_SCSI_DMACR_CS			(1 << 7)	// C/-S（データバスの論理。エミュレータでは論理値で扱うので使わない）
#define	C6272_SCSI_DMACR_INT		(1 << 1)	// DMA INT（DMA終了割り込み許可）
#define	C6272_SCSI_DMACR_EBL		(1 << 0)	// DMA EBL（DMA有効）

// SCSI DMACR (REG.0B READ)
#define	C6272_SCSI_DMASTAT_END		(1 << 0)	// DMA END 

// KR CR
#define	C6272_KR_CR_REN				(1 << 0)	// KRを有効 
#define	C6272_KR_CR_RINT			(1 << 1)	// ラスター割り込み許可 
#define	C6272_KR_RASTER_MASK		(0x1ff)		// ラスター監視のラスター番号（0〜261）

// KS_MODE (REG.50) のビット 
#define	C6272_KS_MODE_READ_EN1		(1 << 0)	// READ EN#1 
#define	C6272_KS_MODE_READ_EN2		(1 << 1)	// READ EN#2 
#define	C6272_KS_MODE_DIV0			(1 << 2)	// DIV0 
#define	C6272_KS_MODE_DIV1			(1 << 3)	// DIV1 
#define	C6272_KS_MODE_DIV_SHIFT		(2)			// DIV1:DIV0 を取り出す際のシフト量 
#define	C6272_KS_MODE_DIV_MASK		(0x3)		// DIV1:DIV0 (2bit) 
 
// KS_CR0/KS_CR1 (REG.51/52) のビット 
#define	C6272_KS_CR_RING_BUF		(1 << 0)	// RING BUF (0=シーケンシャル、1=リング) 
#define	C6272_KS_CR_BUF_END			(1 << 1)	// BUF END (エンドアドレス割り込み許可) 
#define	C6272_KS_CR_BUF_HALF		(1 << 2)	// BUF HALF (ハーフアドレス割り込み許可) 
 
// KS_STAT (REG.53) のビット 
#define	C6272_KS_STAT_END1			(1 << 0)	// SOUND END#1 
#define	C6272_KS_STAT_HALF1			(1 << 1)	// SOUND HALF#1 
#define	C6272_KS_STAT_END2			(1 << 2)	// SOUND END#2 
#define	C6272_KS_STAT_HALF2			(1 << 3)	// SOUND HALF#2 
 
// ステータスレジスタマスク 
#define	C6272_SR_MASK_AR			(0x7f << 0)		// アドレスレジスタの値 
#define	C6272_SR_MASK_STAT			(0x3f << 9)		// ステータス 
#define	C6272_SR_MASK_SCSI_CBSTAT	(0xff << 16)	// SCSIバスステータス 
#define	C6272_SR_MASK_SCSI_SBCODE	(0xff << 24)	// SCSIサブコード 

// ステータスレジスタ割り込みステータスビット 
#define	C6272_SR_STAT_IRQ_SCSIBK	(1 << 14)		// SCSIブロック割り込み 
#define	C6272_SR_STAT_IRQ_SCDMA		(1 << 13)		// SCSI END割り込み 
#define	C6272_SR_STAT_IRQ_SBCODE	(1 << 12)		// CD-ROM サブコード割り込み 
#define	C6272_SR_STAT_IRQ_RASTER	(1 << 11)		// ラスター割り込み 
#define	C6272_SR_STAT_IRQ_SOUND		(1 << 10)		// サウンドバッファ割り込み 
#define	C6272_SR_STAT_BUSY			(1 <<  9)		// KRAM Busy状態。本エミュレータでは立たない 

namespace c62emu {
namespace c6272 {

class Register {
public:
	Register() { }
	virtual ~Register() { }

	// 32bitアクセス 
	inline void setReg(u8 no, u32 value) {
		mReg[no] = value;
	}
	inline u32 getReg(u8 no) {
		return (mReg[no]);
	}

	// 16bitアクセス 
	inline void writeRegL(u8 no, u16 value) {
		mReg[no] = (mReg[no] & ~0xffff) | (value & 0xffff);
	}
	inline void writeRegH(u8 no, u16 value) {
		mReg[no] = (mReg[no] & ~0xffff0000) | ((value & 0xffff) << 16);
	}
	inline u16 readRegL(u8 no) {
		return (mReg[no] & 0xffff);
	}
	inline u16 readRegH(u8 no) {
		return ((mReg[no] >> 16) & 0xffff);
	}

	// ラスターカウンタ。CPUからは見えない（REG.44 は、割り込みを出すラスターを書くだけ） 
	inline void setRasterCount(u16 count) {
		mRasterCount = count;
	}
	inline u16 getRasterCount() {
		return (mRasterCount);
	}

	inline void writeAddressReg(u16 addr) {
		mAddressReg = addr & 0x7f;
		SET_SR_AR(addr);
	}
	inline u32 readStatusReg() {
		return (mStatusReg);
	}

	// SR
	inline void clearSR() {
		mStatusReg = 0;
	}
	inline void SET_SR_AR(u32 ar) {
		mStatusReg = (mStatusReg & ~C6272_SR_MASK_AR) | (ar & C6272_SR_MASK_AR);
	}
	inline void SET_SR_STAT_IRQ_SCSIBK() {
		mStatusReg = (mStatusReg & ~C6272_SR_STAT_IRQ_SCSIBK) | C6272_SR_STAT_IRQ_SCSIBK;
	}
	inline void SET_SR_STAT_IRQ_SCDMA() {
		mStatusReg = (mStatusReg & ~C6272_SR_STAT_IRQ_SCDMA) | C6272_SR_STAT_IRQ_SCDMA;
	}
	inline void CLR_SR_STAT_IRQ_SCSIBK() {
		mStatusReg &= ~C6272_SR_STAT_IRQ_SCSIBK;
	}
	inline void CLR_SR_STAT_IRQ_SCDMA() {
		mStatusReg &= ~C6272_SR_STAT_IRQ_SCDMA;
	}
	inline void SET_SR_STAT_IRQ_SBCODE() {
		mStatusReg = (mStatusReg & ~C6272_SR_STAT_IRQ_SBCODE) | C6272_SR_STAT_IRQ_SBCODE;
	}
	inline void SET_SR_STAT_IRQ_RASTER() {
		mStatusReg = (mStatusReg & ~C6272_SR_STAT_IRQ_RASTER) | C6272_SR_STAT_IRQ_RASTER;
	}
	inline void SET_SR_STAT_IRQ_SOUND() {
		mStatusReg = (mStatusReg & ~C6272_SR_STAT_IRQ_SOUND) | C6272_SR_STAT_IRQ_SOUND;
	}
	inline void CLR_SR_STAT_IRQ_SBCODE() {
		mStatusReg &= ~C6272_SR_STAT_IRQ_SBCODE;
	}
	inline void CLR_SR_STAT_IRQ_RASTER() {
		mStatusReg &= ~C6272_SR_STAT_IRQ_RASTER;
	}
	inline void CLR_SR_STAT_IRQ_SOUND() {
		mStatusReg &= ~C6272_SR_STAT_IRQ_SOUND;
	}
	inline void SET_SR_STAT_BUSY() {
		mStatusReg = (mStatusReg & ~C6272_SR_STAT_BUSY) | C6272_SR_STAT_BUSY;
	}
	inline void SET_SR_SCSI_CBSTAT(u32 s) {
		mStatusReg = (mStatusReg & ~C6272_SR_MASK_SCSI_CBSTAT) | (s & C6272_SR_MASK_SCSI_CBSTAT);
	}
	inline void SET_SR_SCSI_SBCODE(u32 c) {
		mStatusReg = (mStatusReg & ~C6272_SR_MASK_SCSI_SBCODE) | (c & C6272_SR_MASK_SCSI_SBCODE);
	}

private:
	u32	mReg[0x62];
	u32	mAddressReg;
	u32	mStatusReg;
	u16	mRasterCount;
};

}	// c6272
}	// c62emu

#endif	// __C62EMU_C6272_REG_H__

