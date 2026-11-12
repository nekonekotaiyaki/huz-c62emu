//--------------------------------------------------------------------------------------------------
// File		: clock_timing.h
// Desc		: クロック定義 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_CLOCK_TIMING_H__
#define	__C62EMU_CLOCK_TIMING_H__


// 基本サイクル 
#define	C62EMU_MCLK_H_ACTIVE			(2262)    // 42.95MHz で 1 ライン(63.556us)
#define	C62EMU_MCLK_H_BLANK				(468)
#define	C62EMU_MCLK_V_BLANK				(24570)    // 9H分 
#define	C62EMU_MCLK_H_LINE				(C62EMU_MCLK_H_ACTIVE + C62EMU_MCLK_H_BLANK)

// 分周比 
#define	C62EMU_MCLK_DIVISION_AURORA		(1)
#define	C62EMU_MCLK_DIVISION_CPU		(2)
#define	C62EMU_MCLK_DIVISION_PSG		(6)
#define	C62EMU_MCLK_DIVISION_DCLK_320	(6)
#define	C62EMU_MCLK_DIVISION_DCLK_256	(8)	// CAUTION: 341.25 を切り捨てている 

// 各クロック 
#define	C62EMU_CLOCK_PSG				(C62EMU_MCLK_H_LINE / C62EMU_MCLK_DIVISION_PSG)
#define	C62EMU_CLOCK_AURORA				(C62EMU_MCLK_H_LINE / C62EMU_MCLK_DIVISION_AURORA)
#define	C62EMU_CLOCK_DCLK_320			(C62EMU_MCLK_H_LINE / C62EMU_MCLK_DIVISION_DCLK_320)
#define	C62EMU_CLOCK_DCLK_256			(C62EMU_MCLK_H_LINE / C62EMU_MCLK_DIVISION_DCLK_256)
#define	C62EMU_CLOCK_CPU_H_ACTIVE		(C62EMU_MCLK_H_ACTIVE / C62EMU_MCLK_DIVISION_CPU)
#define	C62EMU_CLOCK_CPU_H_BLANK		(C62EMU_MCLK_H_BLANK / C62EMU_MCLK_DIVISION_CPU)
#define	C62EMU_CLOCK_CPU_V_BLANK		(C62EMU_MCLK_V_BLANK / C62EMU_MCLK_DIVISION_CPU)

#endif	// __C62EMU_CLOCK_TIMING_H__

