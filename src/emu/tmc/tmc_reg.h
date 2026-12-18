//--------------------------------------------------------------------------------------------------
// File		: tmc_reg.h
// Desc		: タイマ制御部（TMC）のレジスタ番号と、ビット
//			: 出典: FXGA_GA.WRI 第2章、FXGABOAD.WRI 2.6
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_TMC_REG_H__
#define	__C62EMU_TMC_REG_H__

// レジスタ番号（バスが、アドレスを変換して渡す）
#define	TMC_REG_TCR			(0)		// タイマ制御レジスタ（IO_TIMER_TCR。3ビットのみ有効）
#define	TMC_REG_TMR			(1)		// タイマレジスタ（IO_TIMER_TMR。カウンタの初期値）
#define	TMC_REG_DWC			(2)		// タイマカウンタ（IO_TIMER_DWC。読み出しのみ）

// TCR のビット
#define	TMC_TCR_TIREQ		(1 << 2)	// タイマ割り込み要求。ボローでセット。0を書くとクリア
#define	TMC_TCR_TCE			(1 << 1)	// タイマカウント許可
#define	TMC_TCR_TIEN		(1 << 0)	// タイマ割り込み許可
#define	TMC_TCR_MASK		(0x07)		// 有効なビット

#define	TMC_INIT_TMR		(0xFFFF)	// リセット後の TMR
#define	TMC_INIT_DWC		(0xFFFF)	// リセット後の DWC

// カウントクロックは、システムクロック（42.95454MHz）の 1/30（1.431818MHz、698.4128ns）
#define	TMC_CLOCK_DIV		(30)

#endif	// __C62EMU_TMC_REG_H__
