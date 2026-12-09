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

	// エミュレータとして不定にしないための初期値。ハードの初期値ではない（リセットでは触らない）
	memset(mW, 0, sizeof(mW));
	memset(mBatPipe, 0, sizeof(mBatPipe));
	memset(mBatLatch, 0, sizeof(mBatLatch));
	memset(mMpW, 0, sizeof(mMpW));
	memset(mMpA, 0, sizeof(mMpA));
	memset(mHReg, 0, sizeof(mHReg));
	mMpsw = 0;
	mRaster = 0;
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

	// マイクロプログラム RAM は、リセットで初期化されるという記述がない。変更しない。
	// A側は、その時のマイクロプログラムをラッチする。MPSW はレジスタなので0 
	for (u32 i = 0; i < 16; i++) {
		mMpA[i] = mMpW[i];
	}
	mMpsw = 0;

	// CGワードバッファ、BATパイプ、BATラッチは、リセットで初期化されるという記述がない。変更しない 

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
				AdvanceBat();				// 1DCKごとにBATが進む 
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

					// パレットバンクは、BATラッチの D15-12。4色、16色の外部ブロックだけ有効 
					if ((mPl[p].mode == 0x9) || (mPl[p].mode == 0xa)) {
						mLine.group[p][m + 1].bank = (u8)((mBatLatch[p].data >> 12) & 0xf);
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
	static const u8 batReg[C62EMU_KING_BG_PLANES][2] = {
		{ C6272_REG_BG_BAT0, C6272_REG_BG_SBAT0 },
		{ C6272_REG_BG_BAT1, C6272_REG_BG_BAT1 },
		{ C6272_REG_BG_BAT2, C6272_REG_BG_BAT2 },
		{ C6272_REG_BG_BAT3, C6272_REG_BG_BAT3 },
	};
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
		pl->bat[0] = ((u32)(mHReg[batReg[p][0]] & 0x7f)) << 10;
		pl->bat[1] = ((u32)(mHReg[batReg[p][1]] & 0x7f)) << 10;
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
// AdvanceBat
// Desc		: 1DCK分、BATを進める。パイプの出口にあるBATが、ラッチに入る（読んでから2DCK後）。
//			: 読み出しがなかったDCKでは、ラッチは前の値のまま 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Bg::AdvanceBat()
{
	for (u32 p = 0; p < C62EMU_KING_BG_PLANES; p++) {
		if (mBatPipe[p][1].pending) {
			mBatLatch[p] = mBatPipe[p][1];
			mBatLatch[p].pending = 0;
		}
		mBatPipe[p][1] = mBatPipe[p][0];
		mBatPipe[p][0].pending = 0;
	}
}
//--------------------------------------------------------------------------------------------------
// Locate
// Desc		: 原画のX座標（ドット単位）から、使う画面と画面内の座標を求める。
//			: 主画面の外は、副画面円筒（SP=1）なら副画面を敷き詰める。SP=0 は透明 
// Param	: 面 
//			: 表示ライン 
//			: 原画のX（ドット単位。スクロール済みの座標）
//			: 画面内のX（出力）
//			: 画面内のY（出力）
//			: 画面（出力。0=主画面、1=副画面）
// Return	: true=画面がある、false=透明 
//--------------------------------------------------------------------------------------------------
bool Bg::Locate(const PLANE *pl, s32 line, s32 xs, u32 *x, u32 *y, u32 *s)
{
	u32 xx = (u32)xs & pl->mask;
	u32 yy = (u32)(line + pl->bsy) & pl->mask;
	u32 ss = 0;
	if ((xx >= (1u << pl->n[0])) || (yy >= (1u << pl->m[0]))) {
		if (!pl->sp) {
			return (false);
		}
		ss = 1;
		xx &= (1u << pl->n[1]) - 1;
		yy &= (1u << pl->m[1]) - 1;
	}
	*x = xx;
	*y = yy;
	*s = ss;
	return (true);
}
//--------------------------------------------------------------------------------------------------
// ExecMicro
// Desc		: マイクロプログラムの1サイクル分（1バンク）を実行する。
//			: 今は、非回転面の内部ドットと外部ブロックだけ。他は何もしない 
// Param	: 表示ライン 
//			: ブロック 
//			: バンク（0=A、1=B）
//			: サイクル（0-7）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Bg::ExecMicro(s32 line, s32 m, u32 bank, u32 cycle)
{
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

	// TODO: 回転面（bit5）は未実装 
	if (mi & 0x20) {
		return;
	}
	bool external = ((pl->mode >= 0x9) && (pl->mode <= 0xf));
	bool internal = ((pl->mode >= 0x1) && (pl->mode <= 0x5));
	if (mi & 0x10) {
		// BAT読み出し。bit3 は無視 
		if (external) {
			ExecBat(line, m, bank, cycle, p);
		}
		return;
	}

	// CAUTION: 面形式に合わない読み出し（外部ブロックの直接CG、内部ドットのBAT参照CG）は、
	//			マニュアルに記述がない。何もしない 
	if (mi & 0x08) {
		if (external) {
			ExecExternalCg(line, bank, cycle, mi & 0x7, p);
		}
	}
	else if (internal) {
		ExecInternalCg(line, m, bank, mi & 0x7, p);
	}
}
//--------------------------------------------------------------------------------------------------
// ExecBat
// Desc		: BAT読み出し（外部ブロック、外部ドット）。DCK T=8m+c に読んだBATは、T+2 のCGから見える。
//			: そのBATが参照されるCGの位置は 8m+c+2（ブロック (c+2)/8、サイクル (c+2)%8）なので、
//			: その位置のBATを読む。外部ブロックはグループのBAT、外部ドットはサイクル=ドット位置のBAT
// Param	: 表示ライン 
//			: ブロック 
//			: バンク 
//			: サイクル 
//			: 面 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Bg::ExecBat(s32 line, s32 m, u32 bank, u32 cycle, u32 p)
{
	const PLANE *pl = &mPl[p];
	BAT *e = &mBatPipe[p][0];
	memset(e, 0, sizeof(*e));
	e->pending = 1;

	// 参照されるCGのブロック。サイクル6,7のBATは次のブロックのBATになる 
	s32 mc = m + (s32)((cycle + 2) >> 3);
	s32 f = pl->bsx & 0x7;
	s32 q = (pl->bsx - f) / 8;
	bool dot = (pl->mode >= 0xe);
	u32 x, y, s;
	if (!Locate(pl, line, 8 * (mc + q + 1) + (dot ? (s32)((cycle + 2) & 7) : 0), &x, &y, &s)) {
		e->tr = 1;
		return;
	}

	// CAUTION: サイズの範囲（3-10）の外は未定義。シフトが負になるときは0にする 
	u32 addr;
	if (pl->mode == 0xe) {
		// 外部ドット 64K: 1ドット1ワード 
		s32 sh = (s32)pl->n[s];
		addr = pl->bat[s] + (y << sh) + x;
	}
	else if (pl->mode == 0xf) {
		// 外部ドット 16M: 2ドット（YYとUV）で1ワード 
		s32 sh = (s32)pl->n[s] - 1;
		if (sh < 0) {
			sh = 0;
		}
		addr = pl->bat[s] + (y << sh) + (x >> 1);
	}
	else {
		s32 sh = (s32)pl->n[s] - 3;
		if (sh < 0) {
			sh = 0;
		}
		addr = pl->bat[s] + ((y >> 3) << sh) + (x >> 3);
	}
	addr &= 0x1ffff;
	e->s = (u8)s;
	e->data = mBus->read(mPage, (bank << 17) | addr);
}
//--------------------------------------------------------------------------------------------------
// ExecInternalCg
// Desc		: 内部ドットのCG読み出し（直接）
// Param	: 表示ライン 
//			: ブロック 
//			: バンク 
//			: CGオフセット 
//			: 面 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Bg::ExecInternalCg(s32 line, s32 m, u32 bank, u32 j, u32 p)
{
	// 1画素あたりのビット数のlog2。モード 1-5（4色、16色、256色、64K、16M）
	static const u8 bpp[6] = { 0, 1, 2, 3, 4, 4 };

	const PLANE *pl = &mPl[p];
	u32 b = bpp[pl->mode];

	// 読み出すグループ。BSX = 8q + f（f=0-7）のとき、ブロックmで原画のグループ m+q+1 を読む 
	s32 f = pl->bsx & 0x7;
	s32 q = (pl->bsx - f) / 8;
	u32 x, y, s;
	if (!Locate(pl, line, 8 * (m + q + 1), &x, &y, &s)) {
		return;
	}

	// CAUTION: サイズの範囲（3-10）の外は未定義。シフトが負になるときは0にする 
	s32 sh = (s32)pl->n[s] + (s32)b - 4;
	if (sh < 0) {
		sh = 0;
	}
	u32 addr = (pl->cg[s] + (y << sh) + ((x >> 3) << (b - 1)) + j) & 0x1ffff;
	mW[p][j] = mBus->read(mPage, (bank << 17) | addr);
}
//--------------------------------------------------------------------------------------------------
// ExecExternalCg
// Desc		: 外部ブロック、外部ドットのCG読み出し（BAT参照）。使うBATは、その時点のBATラッチ。
//			: BATが間に合っていなければ前のBATのままで、「8ドット左」の絵になる 
// Param	: 表示ライン 
//			: バンク 
//			: サイクル（外部ドットでは、ワードの格納位置）
//			: CGオフセット 
//			: 面 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Bg::ExecExternalCg(s32 line, u32 bank, u32 cycle, u32 j, u32 p)
{
	// 1画素あたりのビット数のlog2（モード 9-D の下位3bit が色）と、キャラクタのシフト量 
	static const u8 bpp[6] = { 0, 1, 2, 3, 4, 4 };
	static const u8 chrShift[6] = { 0, 3, 4, 5, 6, 6 };

	const PLANE *pl = &mPl[p];
	const BAT *bat = &mBatLatch[p];
	if (bat->tr) {
		return;
	}
	u32 addr;
	if (pl->mode >= 0xe) {
		// 外部ドット。1ドットごとにBATを読むので、ワードの位置はサイクル 
		// 64K: CG = cgb + キャラ。16M: CG = cgb + キャラ*2 + オフセット（YY が 0、UV が 1）
		// CAUTION: 16M のオフセットは 0,1 だけ。範囲外は下位1bitだけ使う。64K はオフセットを使わない 
		u32 chr = bat->data;
		if (pl->mode == 0xe) {
			addr = (pl->cg[bat->s] + chr) & 0x1ffff;
		}
		else {
			addr = (pl->cg[bat->s] + (chr << 1) + (j & 1)) & 0x1ffff;
		}
		mW[p][cycle] = mBus->read(mPage, (bank << 17) | addr);
		return;
	}
	u32 color = pl->mode & 0x7;
	u32 b = bpp[color];

	// 行は、画面内のY。ラスターごとに同じなので、ここで求める 
	u32 y = (u32)(line + pl->bsy) & pl->mask;
	if (bat->s) {
		y &= (1u << pl->m[1]) - 1;
	}
	u32 chr = bat->data & 0xfff;
	addr = (pl->cg[bat->s] + (chr << chrShift[color]) + ((y & 7) << (b - 1)) + j) & 0x1ffff;
	mW[p][j] = mBus->read(mPage, (bank << 17) | addr);
}

}	// c6272
}	// c62emu

