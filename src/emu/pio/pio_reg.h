//--------------------------------------------------------------------------------------------------
// File		: pio_reg.h
// Desc		: PIO（デバッガ・パラレルポート）のレジスタ番号と、ビット
//			: 出典: FXGABOAD.WRI 2.3（アドレスと R/W、8ビット幅だけ。ビットの意味の記述はない）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_PIO_REG_H__
#define	__C62EMU_PIO_REG_H__

// レジスタ番号（バスが、アドレスを変換して渡す。A2、A1 が番号）
#define	PIO_REG_DATA_IN		(0)		// F800_0000。ホストが置いたデータを読む
#define	PIO_REG_DATA_OUT	(1)		// F800_0002。ホストへ渡すデータを書く（書くと出力バッファが埋まる）
#define	PIO_REG_CTRL		(2)		// F800_0004。状態と、ボードが出す線
#define	PIO_REG_RSV			(3)		// F800_0006。資料にない
#define	PIO_REG_COUNT		(4)

// PIO_REG_CTRL のビット
// CAUTION: ビットの意味は資料にない。ROM とホスト側ドライバの動きからの推測
#define	PIO_CTRL_OBF		(1 << 2)	// 読み: 出力バッファが埋まっている（1）。ホストが応答すると 0
#define	PIO_CTRL_STB		(1 << 3)	// 読み: ホストのストローブ線のレベル（0 でデータ有効）
#define	PIO_CTRL_ACK		(1 << 4)	// 読み書き: ボードの応答線。ホスト側の状態に見える（0 で有効）
#define	PIO_CTRL_B5			(1 << 5)	// 読み書き: ROM が起動時に 1 にする。意味は不明（値を持つだけ）
#define	PIO_CTRL_OUT_MASK	(PIO_CTRL_ACK | PIO_CTRL_B5)	// ボードが書けるビット
#define	PIO_CTRL_UNUSED		(0xC3)		// 使っていないビット（0、1、6、7）。実機の観測では、読むと 1

// PIO_REG_RSV（F800_0006）を読んだ値。実機の観測値（1回だけ）。意味は不明
#define	PIO_RSV_VALUE		(0x02)

#endif	// __C62EMU_PIO_REG_H__
