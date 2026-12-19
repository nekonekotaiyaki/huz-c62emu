//--------------------------------------------------------------------------------------------------
// File		: kport_reg.h
// Desc		: K-PORT（キーパッドインターフェース）のレジスタ番号と、ビット
//			: 出典: FXGABOAD.WRI 2.5
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_KPORT_REG_H__
#define	__C62EMU_KPORT_REG_H__

// レジスタ番号（バスが、アドレスを変換して渡す）。ポート #0 が 0〜2、#1 が 3〜5
#define	KPORT_REG_CRSR		(0)		// 書き: コントロール（IO_K0_CR）、読み: ステータス（IO_K0_SR）
#define	KPORT_REG_DL		(1)		// データ下位16ビット（IO_K0_DATA）。読むと END と割り込みがクリアされる
#define	KPORT_REG_DH		(2)		// データ上位16ビット（IO_K0_DH）
#define	KPORT_REG_PER_PORT	(3)
#define	KPORT_PORT_COUNT	(2)

// コントロールレジスタ（書き）とステータスレジスタ（読み）のビット
#define	KPORT_CR_TRG		(1 << 0)	// 転送要求。1を書くと転送を開始する
#define	KPORT_CR_MOD		(1 << 1)	// 1で転送要求すると、タップなどにクリア信号を出す
#define	KPORT_CR_IOS		(1 << 2)	// 転送要求のとき、0なら出力、1なら入力
#define	KPORT_SR_TRG		(1 << 0)	// 転送中
#define	KPORT_SR_MOD		(1 << 1)
#define	KPORT_SR_IOS		(1 << 2)
#define	KPORT_SR_END		(1 << 3)	// 転送終了。データレジスタ（DL）を読むとクリア

// 転送データ（32ビット）。D31〜D28 は接続されている装置のシグネチャ
#define	KPORT_SIG_PAD		(0xF)		// 標準パッド（D31〜D28 = 1111）
#define	KPORT_SIG_MOUSE		(0xD)		// マウス（D31〜D28 = 1101）
#define	KPORT_SIG_TAP		(0xE)		// マルチタップ（D31〜D28 = 1110）
#define	KPORT_SIG_SHIFT		(28)

// マウスのデータ。D15〜D8 が X、D7〜D0 が Y（符号付き8ビット）。D17=SW-R、D16=SW-L（押すと1）
#define	KPORT_MOUSE_BIT_L	(16)		// SW-L のビット位置
#define	KPORT_MOUSE_BIT_R	(17)		// SW-R のビット位置
#define	KPORT_MOUSE_MAX		(127)		// カウント範囲は -127〜+127。範囲外は張り付く（81h、7Fh）

// マルチタップの台数
#define	KPORT_TAP_MIN		(1)
#define	KPORT_TAP_MAX		(6)			// 口ごとのパッドの定義は6個（pad00〜pad05、pad10〜pad15）。資料のタップは、コネクタ数2〜5個

// ポートにつなぐ装置
enum KportDevice {
	KPORT_DEV_NONE = 0,		// なにもつないでいない
	KPORT_DEV_PAD,			// 標準パッド
	KPORT_DEV_MOUSE,		// マウス
	KPORT_DEV_MULTITAP,		// マルチタップ（口ごとに、装置を KPORT_TAP_MAX 個まで）
	KPORT_DEV_COUNT
};

// つなぐ装置1つ。dev は NONE、PAD、MOUSE のどれか。id は、IInput に渡す定義の番号（パッドは padId、マウスは mouseId）
struct KPORTDEV {
	KportDevice	dev;
	u32	id;
};

// 口1つぶんの設定。呼び出し側（アプリ層）が、設定から作って Machine に渡す。Machine は、設定ファイルの形を知らない。
// dev が PAD、MOUSE なら id が定義の番号。MULTITAP なら tap の先頭から taps 個が、コネクタ 0 番から順の装置
struct KPORTSETTING {
	KportDevice	dev;
	u32	id;
	KPORTDEV	tap[KPORT_TAP_MAX];
	u32	taps;
};

#endif	// __C62EMU_KPORT_REG_H__
