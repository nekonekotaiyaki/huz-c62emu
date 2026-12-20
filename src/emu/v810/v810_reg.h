//--------------------------------------------------------------------------------------------------
// File		: v810_reg.h
// Desc		: V810 レジスタ・実行コンテキスト
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_V810_REG_H__
#define	__C62EMU_V810_REG_H__

#include "common/types.h"
#include "interface/ibus.h"

// PSW（Program Status Word）
#define	V810_PSW_Z				(1u << 0)
#define	V810_PSW_S				(1u << 1)
#define	V810_PSW_OV				(1u << 2)
#define	V810_PSW_CY				(1u << 3)
#define	V810_PSW_FPR			(1u << 4)
#define	V810_PSW_FUD			(1u << 5)
#define	V810_PSW_FOV			(1u << 6)
#define	V810_PSW_FZD			(1u << 7)
#define	V810_PSW_FIV			(1u << 8)
#define	V810_PSW_FRO			(1u << 9)
#define	V810_PSW_ID				(1u << 12)
#define	V810_PSW_AE				(1u << 13)
#define	V810_PSW_EP				(1u << 14)
#define	V810_PSW_NP				(1u << 15)
#define	V810_PSW_I_SHIFT		(16)
#define	V810_PSW_I_MASK			(0xFu << V810_PSW_I_SHIFT)
#define	V810_PSW_WRITABLE_MASK	(0x000FF3FFu)	// bit31-20、11、10 は常に0

// システムレジスタ番号
#define	V810_SR_EIPC			(0)
#define	V810_SR_EIPSW			(1)
#define	V810_SR_FEPC			(2)
#define	V810_SR_FEPSW			(3)
#define	V810_SR_ECR				(4)
#define	V810_SR_PSW				(5)
#define	V810_SR_PIR				(6)
#define	V810_SR_TKCW			(7)
#define	V810_SR_CHCW			(24)
#define	V810_SR_ADTRE			(25)

// CHCW（Cache Control Word、ユーザーズ・マニュアル 2.2.7）
#define	V810_CHCW_ICC			(1u << 0)		// キャッシュクリア（読むと常に0）
#define	V810_CHCW_ICE			(1u << 1)		// キャッシュ有効
#define	V810_CHCW_ICD			(1u << 4)		// ダンプ（読むと常に0）
#define	V810_CHCW_ICR			(1u << 5)		// リストア（読むと常に0）
#define	V810_CHCW_CEC_SHIFT		(8)				// クリアするエントリ数（12bit）
#define	V810_CHCW_CEN_SHIFT		(20)			// クリア開始エントリ番号（12bit）
#define	V810_CHCW_SA_MASK		(0xFFFFFF00u)	// ダンプ／リストア領域の先頭アドレス（上位24bit）
#define	V810_ICACHE_ENTRIES		(128)			// 128エントリ × 8バイト（ブロック）、サブブロックは4バイト

// 例外コードとハンドラアドレス（ユーザーズ・マニュアル 表6-1）
#define	V810_EXC_CODE_RESET		(0xFFF0)
#define	V810_EXC_ADDR_RESET		(0xFFFFFFF0u)
#define	V810_EXC_CODE_NMI		(0xFFD0)
#define	V810_EXC_ADDR_NMI		(0xFFFFFFD0u)
#define	V810_EXC_ADDR_DUPLEXED	(0xFFFFFFD0u)	// 二重例外のハンドラは NMI と同じ。コードは ECR の上位16bit に入る
#define	V810_EXC_CODE_ADTRAP	(0xFFC0)
#define	V810_EXC_ADDR_ADTRAP	(0xFFFFFFC0u)
#define	V810_EXC_CODE_ILLEGAL	(0xFF90)
#define	V810_EXC_ADDR_ILLEGAL	(0xFFFFFF90u)
#define	V810_EXC_CODE_ZERODIV	(0xFF80)
#define	V810_EXC_ADDR_ZERODIV	(0xFFFFFF80u)
// 浮動小数点例外。ハンドラは共通（FFFFFF60）。FUD、FPR は V810 では例外にならない（TKCW の FUT/FPT が0）
#define	V810_EXC_ADDR_FPU		(0xFFFFFF60u)
#define	V810_EXC_CODE_FRO		(0xFF60)
#define	V810_EXC_CODE_FPR		(0xFF61)		// V810 では発生しない（定義だけ）
#define	V810_EXC_CODE_FUD		(0xFF62)		// V810 では発生しない（定義だけ）
#define	V810_EXC_CODE_FOV		(0xFF64)
#define	V810_EXC_CODE_FZD		(0xFF68)
#define	V810_EXC_CODE_FIV		(0xFF70)
#define	V810_EXC_CODE_TRAP(n)	(0xFFA0 + (n))						// n = TRAP命令のimm5
#define	V810_EXC_ADDR_TRAP(n)	(((n) & 0x10) ? 0xFFFFFFB0u : 0xFFFFFFA0u)
#define	V810_EXC_CODE_INT(n)	(0xFE00 | ((n) << 4))				// n = 0-15
#define	V810_EXC_ADDR_INT(n)	(0xFFFFFE00u | ((n) << 4))

// リセット後の値（データシート 表8-1、ユーザーズ・マニュアル 2.2.5）
#define	V810_PIR_VALUE			(0x00008100u)
#define	V810_TKCW_VALUE			(0x000000E0u)

namespace c62emu {
namespace v810 {

// 命令キャッシュ（ダイレクトマップ、1Kバイト。ユーザーズ・マニュアル 第7章）
// 命令フェッチだけが通る。データの書き込みは見ない（ソフトウェアがクリアする必要がある）。
// CAUTION: キャッシュのヒット／ミスによるサイクル数の違いは再現していない。ICHEEN端子（システム側の
//          許可信号）は常に有効として扱う
class ICache {
public:
	ICache();
	virtual ~ICache();

	void reset();

	// CHCW の ICE
	inline bool isEnabled() const {
		return (mEnabled);
	}
	inline void setEnabled(bool enabled) {
		mEnabled = enabled;
	}

	// CHCW の ICC。cen から cec エントリを無効にする
	void clear(u32 cen, u32 cec);

	// キャッシュ経由でワードを読む（adr はワード境界）。ミスならバスから読んでサブブロックを埋める
	u32 read32(IBus *bus, u32 adr);

	// CHCW の ICD、ICR。ダンプ領域は sa から 1024バイトのデータ、続けて128ワードのタグ
	void dump(IBus *bus, u32 sa);
	void restore(IBus *bus, u32 sa);

private:
	bool	mEnabled;
	u32		mTag[V810_ICACHE_ENTRIES];		// TAG31-TAG10（22bit）
	u8		mValid[V810_ICACHE_ENTRIES];	// bit0: サブブロック0、bit1: サブブロック1
	u32		mData[V810_ICACHE_ENTRIES][2];
};

// 命令関数に渡す実行コンテキスト。
// レジスタとフラグだけを持つ。命令ごとの値（オペランドなど）は持たない（Decoded に入れる）。
class Context {
public:
	Context();
	virtual ~Context();

	// リセット後の状態にする（バスのポインタは変えない）
	void reset();

	// 命令フェッチ（キャッシュが有効ならキャッシュ経由）
	u16 fetch16(u32 adr);

	// 例外・トラップの処理（TRAP命令の動作に同じ）。restorePc は EIPC/FEPC に保存する復帰アドレス
	void raise(u32 code, u32 handler, u32 restorePc);

	// 汎用レジスタ。r0 は常に0（書き込みは無視する）
	inline u32 getReg(u32 no) const {
		return (mR[no & 31]);
	}
	inline void setReg(u32 no, u32 value) {
		if ((no & 31) != 0) {
			mR[no & 31] = value;
		}
	}

	// システムレジスタ。値をそのまま読み書きする（PSW だけは書き込めないビットを0にする）
	inline u32 getSreg(u32 no) const {
		return (mSr[no & 31]);
	}
	inline void setSreg(u32 no, u32 value) {
		mSr[no & 31] = (no & 31) == V810_SR_PSW ? (value & V810_PSW_WRITABLE_MASK) : value;
	}

	// PSW。書き込めないビットは常に0
	inline u32 getPsw() const {
		return (mSr[V810_SR_PSW]);
	}
	inline void setPsw(u32 value) {
		mSr[V810_SR_PSW] = value & V810_PSW_WRITABLE_MASK;
	}

	// PSW のフラグ
	inline bool isFlag(u32 mask) const {
		return ((mSr[V810_SR_PSW] & mask) != 0);
	}
	inline void setFlag(u32 mask, bool on) {
		mSr[V810_SR_PSW] = on ? (mSr[V810_SR_PSW] | mask) : (mSr[V810_SR_PSW] & ~mask);
	}

	inline u32 getPc() const {
		return (mPc);
	}
	inline void setPc(u32 pc) {
		mPc = pc;
	}

	// 実行中の命令のサイクル数。Core が命令ごとに初期化する
	inline u32 getCyc() const {
		return (mCyc);
	}
	inline void setCyc(u32 cyc) {
		mCyc = cyc;
	}

	// HALT 状態
	inline bool isHalted() const {
		return (mHalted);
	}
	inline void setHalted(bool halted) {
		mHalted = halted;
	}

	// ビットストリング命令の実行途中（再開のときは準備のサイクルを払わない）
	inline bool isBstrBusy() const {
		return (mBstrBusy);
	}
	inline void setBstrBusy(bool busy) {
		mBstrBusy = busy;
	}

	// 命令の補助。レジスタとフラグだけを触る（命令ごとの値は引数で受け取る）
	// Z, S, OV, CY をまとめて更新する（他のPSWビットは変えない）
	void updateZsovcy(u32 res, bool ov, bool cy);

	// CY を変えずに Z, S, OV を更新する
	void updateZsov(u32 res, bool ov);

	// 加算・減算。結果を返して、Z, S, OV, CY を更新する（sub32 は a - b）
	u32 add32(u32 a, u32 b);
	u32 sub32(u32 a, u32 b);

	// シフト。reg2 のレジスタを n ビット（0-31）シフトして、Z, S, OV, CY を更新する。
	// CY は最後にシフトアウトされたビット（シフト数0なら0）
	void shl(u32 reg2, u32 n);
	void shr(u32 reg2, u32 n);
	void sar(u32 reg2, u32 n);

	// 論理演算の結果を reg2 に書く。CY は変化しない、OV=0
	void storeLogic(u32 reg2, u32 res);

	// 浮動小数点の演算結果のフラグ。CY と S は結果の符号、OV は0、Z は結果が0
	void updateFloatFlags(u32 bits);

	// 浮動小数点の例外を起こす。flag は先に立てる（EIPSW に保存される）
	void raiseFloat(u32 flag, u32 code, u32 restorePc);

	// 致命的例外。実行を止める
	inline bool isFatal() const {
		return (mFatal);
	}
	inline const char *getFatalReason() const {
		return (mFatalReason);
	}
	inline void setFatal(const char *reason) {
		mFatal = true;
		mFatalReason = reason;
	}

	inline IBus *getBus() const {
		return (mBus);
	}
	inline void setBus(IBus *bus) {
		mBus = bus;
	}

	inline ICache *icache() {
		return (&mIc);
	}

private:
	u32	mR[32];
	u32	mSr[32];
	u32	mPc;
	u32	mCyc;
	IBus	*mBus;
	ICache	mIc;
	bool	mHalted;
	bool	mBstrBusy;
	bool	mFatal;
	const char	*mFatalReason;
};

}	// v810
}	// c62emu

#endif	// __C62EMU_V810_REG_H__
