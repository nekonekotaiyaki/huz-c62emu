//--------------------------------------------------------------------------------------------------
// File		: c6273_reg.h
// Desc		: AURORA レジスタ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_REG_H__
#define	__C62EMU_C6273_REG_H__

#include "common/types.h"

// レジスタ 
#define C6273_REG_CFIFO				(0)		// Command FIFO port
#define C6273_REG_CFST				(1)		// Command FIFO status
#define C6273_REG_CFCTL				(2)		// Command FIFO control
#define C6273_REG_CMTBK				(3)		// CMT bank select
#define C6273_REG_CMTSA				(4)		// CMT start address
#define C6273_REG_CMTCNT			(5)		// CMT byte count
#define C6273_REG_IMSK				(6)		// Interrupt mask
#define C6273_REG_ICLR				(7)		// Interrupt clear
#define C6273_REG_ISTAT				(8)		// Interrupt status
#define C6273_REG_RDBK				(9)		// Read back register
#define C6273_REG_HTIM				(10)	// Horizontal timing
#define C6273_REG_VTIM				(11)	// Vertical timing
#define C6273_REG_SCTAH				(12)	// SCT address Hi (SCTWDCの上位3bitとマージされる)
#define C6273_REG_SPCTL				(13)	// Sprite control
#define C6273_REG_CDRS0				(14)	// CD (Collision Detection) result 0
#define C6273_REG_CDRS1				(15)	// CD (Collision Detection) result 1
#define C6273_REG_SPCLIPL			(16)	// SP window clip X left
#define C6273_REG_SPCLIPT			(17)	// SP window clip Y top
#define C6273_REG_SPCLIPR			(18)	// SP window clip X right
#define C6273_REG_SPCLIPB			(19)	// SP window clip Y bottom
#define C6273_REG_MSTAT				(20)	// Misc. status
#define C6273_REG_ESTAT				(21)	// Error status
#define C6273_REG_DPCTL				(22)	// Display control
#define C6273_REG_SCTL				(23)	// Status control (W/O)
#define C6273_REG_CFG				(24)	// Config (R/O)
#define C6273_REG_TECC				(25)	// TE code control
#define C6273_REG_TECA				(26)	// TE code address
#define C6273_REG_RHIT				(27)	// Raster hit
#define C6273_REG_PETST				(28)	// PE test
#define C6273_REG_MTST				(29)	// Memory test
#define C6273_REG_RES0				(30)	// result register[0]
#define C6273_REG_RES1				(31)	// result register[1]
#define C6273_REG_RES2				(32)	// result register[2]
#define C6273_REG_RES3				(33)	// result register[3]
#define C6273_REG_RES4				(34)	// result register[4]
#define C6273_REG_RES5				(35)	// result register[5]
#define C6273_REG_RES6				(36)	// result register[6]
#define C6273_REG_RES7				(37)	// result register[7]
#define C6273_REG_RES8				(38)	// result register[8]
#define C6273_REG_RES9				(39)	// result register[9]
#define C6273_REG_RES10				(40)	// result register[10]
#define C6273_REG_RES11				(41)	// result register[11]
#define C6273_REG_RES12				(42)	// result register[12]
#define C6273_REG_RES13				(43)	// result register[13]
#define C6273_REG_RES14				(44)	// result register[14]
#define C6273_REG_RES15				(45)	// result register[15]
#define C6273_REG_CMTBUF			(46)	// CMT buffer
#define C6273_REG_TEXBUF			(47)	// Texture buffer
#define	C6273_REG_RASTERIZER0		(48)	// rasterizer register[0] ... 63

// コマンドFIFO 制御 
#define	C6273_CFCTL_AEMPWD_SHIFT	(4)			// almost empty words shift
#define	C6273_CFCTL_AFLWD_SHIFT		(0)			// almost empty words shift
#define	C6273_CFCTL_AEMPWD_MASK		(0xff << 4)	// almost empty words mask
#define	C6273_CFCTL_AFLWD_MASK		(0x0f << 0)	// almost full words mask
 
// コンフィグ 
#define C6273_CFG_TBW				(1 << 10)	// Texuter Buffer width
#define C6273_CFG_TSZ_MASK			(3 << 8)	// Texutre Buffer size mask
#define C6273_CFG_TSZ3				(3 << 8)	// Texuter buffer size
#define C6273_CFG_TSZ2				(2 << 8)	// Texuter buffer size
#define C6273_CFG_TSZ1				(1 << 8)	// Texuter buffer size
#define C6273_CFG_TSZ0				(0 << 8)	// Texuter buffer size
#define C6273_CFG_CREV_MASK			(0xf)		// Chip Revision mask
 
// 割り込み 
#define C6273_INT_RHIT				(1 << 15)	// Raster Hit
#define C6273_INT_HBL				(1 << 14)	// H Blank
#define C6273_INT_VBL				(1 << 13)	// V Blank
#define C6273_INT_HSY				(1 << 12)	// H Sync
#define C6273_INT_VSY				(1 << 11)	// V Sync
#define C6273_INT_RBDONE			(1 << 10)	// ReadBack done
#define C6273_INT_TESYNC			(1 << 9)	// TE Sync
#define C6273_INT_SPDONE			(1 << 8)	// Sprite done
#define C6273_INT_CMDONE			(1 << 7)	// Command Macro done
#define C6273_INT_PESYNC			(1 << 6)	// PE Sync
#define C6273_INT_AEMP				(1 << 5)	// Almost Empty
#define C6273_INT_CSE				(1 << 4)	// Command Sync error
#define C6273_INT_AFL				(1 << 3)	// Almost Full
#define C6273_INT_OVF				(1 << 2)	// Over flow
#define C6273_INT_FSY				(1 << 1)	// Frame sync
 
 // Misc status
#define C6273_MSTAT_SEL				(1 << 15)	// VDP Select
#define C6273_MSTAT_GSTD			(1 << 14)	// Ghost Disable
#define C6273_MSTAT_FGST			(1 << 13)	// Force Ghost
#define C6273_MSTAT_CMBSY			(1 << 12)	// Commnad Macro Busy
#define C6273_MSTAT_BCBSY			(1 << 11)	// Buffer Clear Busy
#define C6273_MSTAT_VBL				(1 << 10)	// Vblank
#define C6273_MSTAT_VSY				(1 << 9)	// Vsync
#define C6273_MSTAT_CMPND			(1 << 8)	// Command Macro Pending
#define C6273_MSTAT_RZBSY			(1 << 7)	// RZ Busy
#define C6273_MSTAT_MBSY			(1 << 6)	// Memory Busy
#define C6273_MSTAT_SBSY			(1 << 5)	// Sprite Busy
#define C6273_MSTAT_TEBSY			(1 << 4)	// TE Busy
#define C6273_MSTAT_PBSY			(1 << 3)	// PE Busy
#define C6273_MSTAT_NTRM			(1 << 0)	// No Termination word
// R/Oのビット（CPUからは書き込めない）
#define C6273_MSTAT_RO_MASK			(C6273_MSTAT_CMBSY | C6273_MSTAT_BCBSY | C6273_MSTAT_VBL | C6273_MSTAT_VSY | \
									 C6273_MSTAT_CMPND | C6273_MSTAT_RZBSY | C6273_MSTAT_MBSY | C6273_MSTAT_SBSY | \
									 C6273_MSTAT_TEBSY | C6273_MSTAT_PBSY)
 
// ステータス制御  
#define C6273_SCTL_HRST				(1 << 1)	// Hard reset
#define C6273_SCTL_SRST				(1 << 0)	// Soft reset
 
// 表示制御 
#define C6273_DPCTL_SVD11_MASK		(7 << 13)	// Select VD11 Mask
#define C6273_DPCTL_VOD				(1 << 12)	// Video out Disable
#define C6273_DPCTL_DTT				(1 << 11)	// Display to Texture Copy
#define C6273_DPCTL_BCM_MASK		(3 << 9)	// BCM Mask
#define C6273_DPCTL_BCM3			(3 << 9)	// Buffer Clear Mode
#define C6273_DPCTL_BCM2			(2 << 9)	// Buffer Clear Mode
#define C6273_DPCTL_BCM1			(1 << 9)	// Buffer Clear Mode
#define C6273_DPCTL_BCM0			(0 << 9)	// Buffer Clear Mode
#define C6273_DPCTL_ASWP			(1 << 8)	// Auto Swap Mode
#define C6273_DPCTL_HCE				(1 << 7)	// Hidden Clear Enable
#define C6273_DPCTL_FSC_MASK		(0x3f)		// Frame Sync Count Mask
 
// Commnad FIFO ステータス 
#define C6273_CFST_AFW_MASK			(0xff)		// Available FIFO word
 
// 水平タイミング 
#define C6273_HTIM_SHB_MASK			(0xff80)	// Start Hblank
#define C6273_HTIM_EHB_MASK			(0x007f)	// End Hblank
 
// 垂直タイミング 
#define C6273_VTIM_SVB_MASK			(0xff80)	// Start Vblank
#define C6273_VTIM_EVB_MASK			(0x007f)	// End Vblank
 
// SCTアドレス（上位）
#define C6273_SCTAH_SCTWDC_MASK		(0x700)		// SCT word count
#define C6273_SCTAH_SBNK_MASK		(0xf8)		// Sprite Bank Select
#define C6273_SCTAH_SCTNO_MASK		(0x7)		// SCT number
 
// スプライト制御 
#define C6273_SPCTL_SCTOFSET_MASK	(0xff00)	// SCT offset
#define C6273_SPCTL_SCTWDC_MASK		(0x00ff)	// SCT word count
 
// CD Result Register
// （CD = Collision Detection、CDRS0/CDRS1それぞれ4グループ分）
#define C6273_CDRST_MASK7			(0xf000)
#define C6273_CDRST_MASK6			(0x0f00)
#define C6273_CDRST_MASK5			(0x00f0)
#define C6273_CDRST_MASK4			(0x000f)
#define C6273_CDRST_MASK3			(0xf000)
#define C6273_CDRST_MASK2			(0x0f00)
#define C6273_CDRST_MASK1			(0x00f0)
#define C6273_CDRST_MASK0			(0x000f)
 
// CMT Bank Select
#define C6273_CMTBK_MASK			(0x1f)		// Command bank select
 
// TE code control（テスト用。通常アクセス不要）
// Rasterizerレジスタへの書き込みは必ずこれを1にした状態で行う
#define C6273_TECC_TEHLD			(1 << 0)	// TE hold。
 
// エラー（Error status register、2.3.18.5）
// 未使用[15:12] / SPSTAT[11:8] / PESTAT[7:4] / TESTAT[3:0]
#define C6273_ESTAT_SPSTAT_MASK		(0x0f00)	// Sprite status（内部ステート、内部ラッチなし）
#define C6273_ESTAT_PESTAT_MASK		(0x00f0)	// PE status
#define C6273_ESTAT_TESTAT_MASK		(0x000f)	// TE status
 
// SPSTAT[3..0]
#define C6273_SPSTAT_BUSY			(1 << 3)	// SP_busy
 
// SPSTAT[2..0] state（3bit、内部ステート番号）
#define C6273_SPSTAT_STATE_STANBY	(0)		// Goコマンド待機
#define C6273_SPSTAT_STATE_BEGIN	(1)		// Go受理、SCTAH/SPCTLを内部ラッチ（1clkで終了）
#define C6273_SPSTAT_STATE_TBLSCAN	(2)		// Fnc.lvl!=0のSCTを検索中
#define C6273_SPSTAT_STATE_TBLLOAD	(3)		// SCT内容を読込み中
#define C6273_SPSTAT_STATE_QO_DRAW	(4)		// 描画開始を通知（1clkで終了）
#define C6273_SPSTAT_STATE_DRAWING	(5)		// 描画実行中
#define C6273_SPSTAT_STATE_DONE		(6)		// SCTWDC個分のスキャン・処理完了（1clkで終了）
 
// PESTAT[3..0]
#define C6273_PESTAT_CANNOT_USE		(1 << 3)	// PE_cannot_use（PEのメモリアクセスが禁止中）
#define C6273_PESTAT_TEXBUF_BUSY	(1 << 2)	// PE_texture_buffer_busy
#define C6273_PESTAT_PIXFIFO_EMPTY	(1 << 1)	// PE_pixel_fifo_empty
#define C6273_PESTAT_IDLE			(1 << 0)	// PE_idle（1の場合、上位3bitのどれかが立っている）
 
// TESTAT[3..0]
#define C6273_TESTAT_MC_BUSY		(1 << 3)	// TE_mc_busy（マイクロコード実行中）
#define C6273_TESTAT_CC_PRFBSY		(1 << 2)	// TE_cc_prfbsy（prfにrasterizer未送信のデータあり）
#define C6273_TESTAT_PRF_FRONT		(1 << 1)	// TE_prf_front（1=front bank使用中）
#define C6273_TESTAT_S123IDLE		(1 << 0)	// TE_s123idle（command fifo ステートマシンがIdle）

namespace c62emu {
namespace c6273 {

class Register {
public:
	Register() { }
	virtual ~Register() { }

	inline void setReg(u8 no, u16 value) {
		mReg[no] = value;
	}
	inline u16 getReg(u8 no) {
		return (mReg[no]);
	}

	// set available fifo word
	inline void SET_AFW(u16 afw) {
		mReg[C6273_REG_CFST] =
			(mReg[C6273_REG_CFST] & ~C6273_CFST_AFW_MASK) | (afw & C6273_CFST_AFW_MASK);
	}

	// IRQ
	inline void SET_IRQ(u16 bit) {
		mReg[C6273_REG_ISTAT] = (mReg[C6273_REG_ISTAT] & ~bit) | bit;
	}
	inline void SET_IRQ_MASK(u16 bit) {
		mReg[C6273_REG_IMSK] = (mReg[C6273_REG_IMSK] & ~bit) | bit;
	}
	inline void SET_IRQ_CLEAR_MASK(u16 bit) {
		mReg[C6273_REG_ICLR] = (mReg[C6273_REG_ICLR] & ~bit) | bit;
	}

private:
	u16	mReg[48 + 64];
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_REG_H__

