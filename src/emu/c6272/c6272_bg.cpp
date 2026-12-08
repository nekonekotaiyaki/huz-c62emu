//--------------------------------------------------------------------------------------------------
// File		: c6272_bg.cpp
// Desc		: KING BG面処理部 
//--------------------------------------------------------------------------------------------------
#include "c6272_bg.h"
#include "c6272_kbus.h"
#include <string.h>

namespace c62emu {
namespace c6272 {

//--------------------------------------------------------------------------------------------------
// Bg
// Desc		: コンストラクタ 
// Param	: レジスタ 
//			: K-BUS
//			: ラスタライザ
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Bg::Bg(Register *r, Kbus *bus, IKingRasterizer *rasterizer)
{
	// 破棄しちゃダメ 
	mReg = r;
	mBus = bus;
	mRasterizer = rasterizer;
}
//--------------------------------------------------------------------------------------------------
// ~Bg
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Bg::~Bg()
{
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Bg::reset()
{
	// レジスタは全部0。A側も0にする 
	for (u32 i = 0; i < (sizeof(mHReg) / sizeof(mHReg[0])); i++) {
		mHReg[i] = 0;
	}

	// CAUTION: マイクロプログラム RAM の初期値は、マニュアルに記述がない。0 にしておく 
	for (u32 i = 0; i < 16; i++) {
		mMpW[i] = 0;
		mMpA[i] = 0;
	}
	mMpsw = 0;

	for (u32 p = 0; p < C62EMU_KING_BG_PLANES; p++) {
		for (u32 i = 0; i < 8; i++) {
			mW[p][i] = 0;
		}
	}

	mRaster = 0;
}
//--------------------------------------------------------------------------------------------------
// onDotClock
// Desc		: 1ラスター分のドットクロック。表示ラインのとき、1ライン分をラスタライザへ渡す 
// Param	: サイクル数（1ラスター分 C62EMU_CLOCK_DCLK_256）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Bg::onDotClock(u32 cycles)
{
	// 表示ライン 
	s32 line = mRaster - C62EMU_VIDEO_TOP_LINE;
	if ((line < 0) || (line >= C62EMU_VIDEO_LINES)) {
		return;
	}
	if (mRasterizer == nullptr) {
		return;
	}

	// グループは、取り出せなかったところは0（透明）のまま 
	memset(&mLine, 0, sizeof(mLine));

	// ライン先頭のレジスタ。REG.10 は即有効、他はA側 
	mLine.mode = mReg->readRegL(C6272_REG_BG_MODE);
	mLine.priority = mHReg[C6272_REG_BG_PRI];
	mLine.fine[0] = (u8)(mHReg[C6272_REG_BG_BSX0] & 0x7);
	mLine.fine[1] = (u8)(mHReg[C6272_REG_BG_BSX1] & 0x7);
	mLine.fine[2] = (u8)(mHReg[C6272_REG_BG_BSX2] & 0x7);
	mLine.fine[3] = (u8)(mHReg[C6272_REG_BG_BSX3] & 0x7);

	// マイクロプログラムを実行して、KRAMからデータを取り出す。
	// m = -2, -1 はプリロール。表示ブロックjは、グループ j-1 と j から作る 
	if (mMpsw) {
		SetupPlanes();
		for (s32 m = -2; m < 32; m++) {
			for (u32 c = 0; c < 8; c++) {
				ExecMicro(line, m, 0, c);	// Aバンク 
				ExecMicro(line, m, 1, c);	// Bバンク 
			}

			// ブロックの終わりで、各面のバッファをグループとして保存して、0に戻す 
			// CAUTION: バッファを0に戻すかどうかは、マニュアルに記述がない。
			//			読まれなかったワードは0（透明）になり、その画素は出ない 
			for (u32 p = 0; p < C62EMU_KING_BG_PLANES; p++) {
				if (m >= -1) {
					for (u32 i = 0; i < 8; i++) {
						mLine.group[p][m + 1].w[i] = mW[p][i];
					}
				}
				for (u32 i = 0; i < 8; i++) {
					mW[p][i] = 0;
				}
			}
		}
	}

	mRasterizer->latchBgLine(line, &mLine);
}
//--------------------------------------------------------------------------------------------------
// onHsync
// Desc		: 水平同期。次のHSYNCで有効なレジスタとマイクロプログラムを、A側に取り込む 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Bg::onHsync()
{
	// Hレジスタ（次のHSYNCで有効）
	mHReg[C6272_REG_BG_PRI] = mReg->readRegL(C6272_REG_BG_PRI);
	for (u8 no = C6272_REG_BG_BAT0; no <= C6272_REG_BG_CG3; no++) {
		mHReg[no] = mReg->readRegL(no);
	}
	for (u8 no = C6272_REG_BG_BSX0; no <= C6272_REG_BG_AFINY0; no++) {
		mHReg[no] = mReg->readRegL(no);
	}

	// CAUTION: マイクロプログラム（RAM と MPSW）がいつ有効になるかは、マニュアルに記述がない。
	//			書き換えが終わったラスターの次のラスターから正常な画像になる（マニュアル）ことと、
	//			次のラスターから有効という記憶から、HSYNCでA側に取り込む。VDCのラスターごとのラッチと同じ方式 
	for (u32 i = 0; i < 16; i++) {
		mMpA[i] = mMpW[i];
	}
	mMpsw = (u8)(mReg->readRegL(C6272_REG_BG_MPCR) & C6272_BG_MPCR_MPSW);

	// 次のラスターへ 
	mRaster++;
}
//--------------------------------------------------------------------------------------------------
// onVsync
// Desc		: 垂直同期。ラスター0（同期パルスの先頭）に戻る 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Bg::onVsync()
{
	mRaster = 0;
}
//--------------------------------------------------------------------------------------------------
// onWriteMicroData
// Desc		: マイクロプログラムデータレジスタ（REG.14）への書き込み。
//			: ロードアドレスレジスタ（REG.13）が指す位置に格納し、REG.13 を +1 する（16回で元に戻る）
// Param	: 書き込んだデータ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Bg::onWriteMicroData(u16 data)
{
	u16 addr = mReg->readRegL(C6272_REG_BG_MPAR) & 0xf;
	mMpW[addr] = data & 0x1ff;
	mReg->writeRegL(C6272_REG_BG_MPAR, (addr + 1) & 0xf);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// SetupPlanes
// Desc		: ライン先頭の設定から、面ごとの設定を作る。REG.10, 16, 2C-2F, 0F は即有効、他はA側 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Bg::SetupPlanes()
{
	static const u8 cgReg[C62EMU_KING_BG_PLANES][2] = {
		{ C6272_REG_BG_CG0, C6272_REG_BG_SCG0 },
		{ C6272_REG_BG_CG1, C6272_REG_BG_CG1 },
		{ C6272_REG_BG_CG2, C6272_REG_BG_CG2 },
		{ C6272_REG_BG_CG3, C6272_REG_BG_CG3 },
	};
	u16 mode = mReg->readRegL(C6272_REG_BG_MODE);
	u16 sp = mReg->readRegL(C6272_REG_BG_SSCR);
	u16 pri = mHReg[C6272_REG_BG_PRI];

	// ページ 
	mPage = (mReg->readRegL(C6272_REG_KRAM_PAGE) & C6272_KRAM_PAGE_BGP) ? 1 : 0;

	for (u32 p = 0; p < C62EMU_KING_BG_PLANES; p++) {
		PLANE *pl = &mPl[p];
		u16 size = mReg->readRegL(C6272_REG_BG_SIZE0 + p);
		pl->mode = (mode >> (4 * p)) & 0xf;
		pl->prio = (pri >> (3 * p)) & 0x7;
		pl->sp = (sp >> p) & 1;

		// BG1-3 は主画面と副画面が同じ 
		pl->n[0] = (size >> 4) & 0xf;
		pl->m[0] = size & 0xf;
		pl->n[1] = (p == 0) ? ((size >> 12) & 0xf) : pl->n[0];
		pl->m[1] = (p == 0) ? ((size >> 8) & 0xf) : pl->m[0];

		// アドレスレジスタの A0-A9 は 0。A/B ビットは使わない 
		pl->cg[0] = ((u32)(mHReg[cgReg[p][0]] & 0x7f)) << 10;
		pl->cg[1] = ((u32)(mHReg[cgReg[p][1]] & 0x7f)) << 10;

		// 座標は円筒。BG0 は 11bit、BG1-3 は 10bit の2の補数 
		pl->mask = (p == 0) ? 2047 : 1023;
		pl->bsx = (s32)(mHReg[C6272_REG_BG_BSX0 + 2 * p] & pl->mask);
		pl->bsy = (s32)(mHReg[C6272_REG_BG_BSY0 + 2 * p] & pl->mask);
		if (pl->bsx > (s32)(pl->mask >> 1)) {
			pl->bsx -= (s32)(pl->mask + 1);
		}
		if (pl->bsy > (s32)(pl->mask >> 1)) {
			pl->bsy -= (s32)(pl->mask + 1);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// ExecMicro
// Desc		: マイクロプログラムの1サイクル分（1バンク）を実行する。
//			: 今は、内部ドットの非回転面のCG読み出しだけ。他は何もしない 
// Param	: 表示ライン 
//			: ブロック 
//			: バンク（0=A、1=B）
//			: サイクル（0-7）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Bg::ExecMicro(s32 line, s32 m, u32 bank, u32 cycle)
{
	// 1画素あたりのビット数のlog2。モード 1-5（4色、16色、256色、64K、16M）
	static const u8 bpp[6] = { 0, 1, 2, 3, 4, 4 };

	u16 mi = mMpA[bank * 8 + cycle];
	if (mi & 0x100) {
		return;		// NOP 
	}
	u32 p = (mi >> 6) & 0x3;
	const PLANE *pl = &mPl[p];

	// プライオリティ 0 の面は処理しない 
	if (pl->prio == 0) {
		return;
	}

	// TODO: 回転面（bit5）、BAT読み出し（bit4）、BAT参照CG（bit3）、外部ブロック/ドット（モード 9-F）は未実装 
	if ((mi & 0x38) != 0) {
		return;
	}
	if ((pl->mode < 1) || (pl->mode > 5)) {
		return;
	}
	u32 b = bpp[pl->mode];
	u32 j = mi & 0x7;

	// 読み出すグループ。BSX = 8q + f（f=0-7）のとき、ブロックmで原画のグループ m+q+1 を読む 
	s32 f = pl->bsx & 0x7;
	s32 q = (pl->bsx - f) / 8;
	s32 g = m + q + 1;
	u32 x = (u32)(8 * g) & pl->mask;
	u32 y = (u32)(line + pl->bsy) & pl->mask;

	// 主画面の外は、副画面円筒（SP=1）なら副画面を敷き詰める。SP=0 は透明（読まない）
	u32 s = 0;
	if ((x >= (1u << pl->n[0])) || (y >= (1u << pl->m[0]))) {
		if (!pl->sp) {
			return;
		}
		s = 1;
		x &= (1u << pl->n[1]) - 1;
		y &= (1u << pl->m[1]) - 1;
	}

	// CAUTION: サイズの範囲（3-10）の外は未定義。シフトが負になるときは0にする 
	s32 sh = (s32)pl->n[s] + (s32)b - 4;
	if (sh < 0) {
		sh = 0;
	}
	u32 addr = (pl->cg[s] + (y << sh) + ((x >> 3) << (b - 1)) + j) & 0x1ffff;
	mW[p][j] = mBus->read(mPage, (bank << 17) | addr);
}

}	// c6272
}	// c62emu

