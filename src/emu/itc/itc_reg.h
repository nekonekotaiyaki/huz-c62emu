//--------------------------------------------------------------------------------------------------
// File		: itc_reg.h
// Desc		: 割り込みコントローラ（ITC）のレジスタ番号と、ビット
//			: 出典: FXGA_GA.WRI 第3章、FXGABOAD.WRI 2.7
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ITC_REG_H__
#define	__C62EMU_ITC_REG_H__

// レジスタ番号（バスが、アドレスを変換して渡す）
#define	ITC_REG_ISR			(0)		// 読み: 割り込みステータス。書き: アドレスエラークリア（IO_ADRERR_CLR）
#define	ITC_REG_IMR			(1)		// 割り込みマスク（1で禁止）
#define	ITC_REG_ILR0		(2)		// 割り込みレベル設定0（73、7B、72、7A）
#define	ITC_REG_ILR1		(3)		// 割り込みレベル設定1（KP、EX、TM）

// 要求線。値は、ISR、IMR のビット位置と同じ
// C6273=D0、C6270B=D1、C6272=D2、C6270A=D3、K-PORT=D4、拡張バス=D5、タイマ=D6
enum ItcLine {
	ITC_LINE_C6273 = 0,
	ITC_LINE_C6270B,
	ITC_LINE_C6272,
	ITC_LINE_C6270A,
	ITC_LINE_KPORT,
	ITC_LINE_EXT,
	ITC_LINE_TIMER,
	ITC_LINE_COUNT
};

#define	ITC_ISR_AERR		(1 << 7)	// アドレスエラー（NMI の要因。ラッチする）
#define	ITC_LINE_MASK_ALL	(0x7F)		// 要求線7本ぶんのビット

// 割り込みレベルの値（3ビット）は、INT8〜INTF = 0〜7。CPU には 8 を足して渡す
#define	ITC_LEVEL_BASE		(8)

#endif	// __C62EMU_ITC_REG_H__

