//--------------------------------------------------------------------------------------------------
// File		: ioc_reg.h
// Desc		: IOC（ゲートアレイのオンボードレジスタ）のレジスタ番号と、ビット
//			: 出典: FXGABOAD.WRI 2.8、SYSBOARD.H（REFMASK、WAIT、KCS）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IOC_REG_H__
#define	__C62EMU_IOC_REG_H__

// レジスタ番号（バスが、アドレスを変換して渡す）
#define	IOC_REG_7AR_A		(0)		// 0C00 HuC6270 #0 のアドレス保持（読み出し専用）
#define	IOC_REG_7AR_B		(1)		// 0C40 HuC6270 #1 のアドレス保持（読み出し専用）
#define	IOC_REG_BKUP		(2)		// 0C80 バックアップメモリ・アクセス許可
#define	IOC_REG_VERSION		(3)		// 0CC0 GA のバージョン（読み出し専用）
#define	IOC_REG_REFMASK		(4)		// 0D00 リフレッシュ・マスク
#define	IOC_REG_WAIT		(5)		// 0D40 I/O ウェイト数設定
#define	IOC_REG_KCS			(6)		// 0D80 K-PORT クロック
#define	IOC_REG_RESET		(7)		// 0700 拡張バスリセット
#define	IOC_REG_COUNT		(8)

// 7up の数（7AR_A、7AR_B）
#define	IOC_7AR_COUNT		(2)

// 拡張バスリセット（IO_IO_RESET）
#define	IOC_RESET_ERST		(1 << 0)	// 1の間、拡張バスとバックアップメモリ拡張バスのリセット信号が有効
#define	IOC_RESET_MASK		(IOC_RESET_ERST)

// バックアップメモリ・アクセス許可（IO_IO_BKUP）。リセット後は0
#define	IOC_BKUP_BRAM		(1 << 0)	// 内蔵バックアップメモリ
#define	IOC_BKUP_CARD		(1 << 1)	// 外付バックアップメモリ
#define	IOC_BKUP_MASK		(IOC_BKUP_BRAM | IOC_BKUP_CARD)

// GA のバージョン（IO_IO_VERSION）。実機（FXGA ボード）で 0001 を読んだ
#define	IOC_VERSION_VALUE	(0x0001)

// K-PORT クロック（IO_IO_KCS）。0 が 1/128、1 が 1/256
#define	IOC_KCS_256			(1 << 0)
#define	IOC_KCS_MASK		(IOC_KCS_256)

#endif	// __C62EMU_IOC_REG_H__
