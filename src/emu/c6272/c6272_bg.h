//--------------------------------------------------------------------------------------------------
// File		: c6272_bg.h
// Desc		: KING BG面処理部 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6272_BG_H__
#define	__C62EMU_C6272_BG_H__

#include "common/types.h"
#include "interface/ivideodevice.h"
#include "interface/ikingrasterizer.h"
#include "c6272_reg.h"

namespace c62emu {
namespace c6272 {

class Kbus;

class Bg : public IVideoDevice {
public:
	Bg(Register *r, Kbus *bus, IKingRasterizer *rasterizer);
	virtual ~Bg();

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// IVideoDevice
	// kickVideo は、使うようになったら Core から呼ぶ 
	virtual void onDotClock(u32 cycles) override;
	virtual void onHsync() override;
	virtual void onVsync() override;
	virtual void kickVideo() override { }

	// CPUからの書き込み（Registerへ書き込んだあとに呼ぶ）
	void onWriteMicroData(u16 data);

	// A側（BGの処理に使う値）
	// Hレジスタは、次のHSYNCで有効になった値 
	inline u16 getRegA(u8 no) {
		return (mHReg[no]);
	}
	// マイクロプログラムは、次のラスターから有効になった値 
	inline u16 getMicro(u8 index) {
		return (mMpA[index & 0xf]);
	}
	inline u8 getMpsw() {
		return (mMpsw);
	}

private:
	// 面ごとの設定。ライン先頭でレジスタから作る（ハードの状態ではない）
	struct PLANE {
		u8	mode;		// REG.10 BG面形式 
		u8	prio;		// REG.12 プライオリティ 
		u8	sp;			// REG.16 副画面円筒（1=副画面、0=透明）
		u8	rsw;		// REG.12 RSW（BG0 だけ。1=アフィン変換の座標を使う）
		u8	n[2];		// 画面サイズ X の指数（0=主画面、1=副画面）
		u8	m[2];		// 画面サイズ Y の指数 
		u32	bat[2];		// BATアドレス（17bit のワードアドレス）。内部ドットでは使わない 
		u32	cg[2];		// CGアドレス（17bit のワードアドレス）
		u32	mask;		// 座標のマスク。BG0=2047、BG1-3=1023 
		s32	bsx;		// 水平スクロール 
		s32	bsy;		// 垂直スクロール 
	};

	// BAT。KRAMから読んで2サイクル後に、BAT参照のCG読み出しから見える 
	struct BAT {
		u8	pending;	// このパイプ段に、読み出した BAT があるか 
		u8	tr;			// 1=その位置は透明（副画面円筒でない主画面の外）。CGは読まない 
		u8	s;			// 0=主画面、1=副画面 
		u8	xl;			// 原画X座標の下位3bit 
		u8	yl;			// 原画Y座標の下位3bit 
		u16	data;		// BATデータ（D15-12=パレットバンク、D11-0=キャラクタ）
	};
	void SetupPlanes();
	void AdvanceBat();
	void Affine(const PLANE *pl, s32 line, s32 sx, s32 *x1, s32 *y1);
	bool Locate(const PLANE *pl, s32 xs, s32 ys, bool cyl, u32 *x, u32 *y, u32 *s);
	void ExecMicro(s32 line, s32 m, u32 bank, u32 cycle);
	void ExecBat(s32 line, s32 m, u32 bank, u32 cycle, u32 p, bool rot);
	void ExecInternalCg(s32 line, s32 m, u32 bank, u32 cycle, u32 j, u32 p, bool rot);
	void ExecExternalCg(u32 bank, u32 cycle, u32 j, u32 p, bool rot);

	Register		*mReg;
	Kbus			*mBus;
	IKingRasterizer	*mRasterizer;
	s32				mRaster;		// VSYNCからのラスター数 
	IKingRasterizer::BGLINE	mLine;	// ラスタライザへ渡す1ライン分 

	PLANE	mPl[C62EMU_KING_BG_PLANES];
	u8		mPage;								// BGが読むKRAMのページ 
	u16		mW[C62EMU_KING_BG_PLANES][8];		// CGワードバッファ（面ごと）
	u8		mSub[C62EMU_KING_BG_PLANES][8];		// 回転面のワード内の画素位置 
	u8		mBank[C62EMU_KING_BG_PLANES][8];	// BATのパレットバンク 
	BAT		mBatPipe[C62EMU_KING_BG_PLANES][2];	// BAT遅延パイプ（2段。[0]が新しい側）
	BAT		mBatLatch[C62EMU_KING_BG_PLANES];	// BATラッチ。BAT参照CGが使う 

	// Hレジスタ（レジスタ番号で引く。使うのは REG.12, 20-2B, 30-3D）
	u16	mHReg[C6272_REG_BG_AFINY0 + 1];

	// マイクロプログラム RAM（9bit × 16）。W側はCPUが書く側、A側はBGが実行する側 
	u16	mMpW[16];
	u16	mMpA[16];
	u8	mMpsw;
};

}	// c6272
}	// c62emu

#endif	// __C62EMU_C6272_BG_H__

