//--------------------------------------------------------------------------------------------------
// File		: c6273_spctrl.cpp
// Desc		: AURORA スプライトコントローラー 
//
// スプライトは、PEを通らず、メモリコントローラへ直接書く動作である。
// 起動（Sprite control registerへの書き込み）で、Texture bufferのSCTを読んで解釈し、
// ラスタライザへ積む。描画そのものは、ほかの描画と同じように、フレームの最後にGPUが、積んだ順に行う。
// ここは、SCTの解釈と、動作時間（SBSY、SPDONE）を受け持つ 
//--------------------------------------------------------------------------------------------------
#include "c6273_spctrl.h"
#include "c6273_timing.h"

namespace c62emu {
namespace c6273 {

// SCTのFnc.lvl 
#define	SCT_FNC_NONE		(0)		// 非表示 
#define	SCT_FNC_NORMAL		(1)		// 通常表示 
#define	SCT_FNC_NORMAL_Z	(2)		// 通常表示+Z比較 
#define	SCT_FNC_SCAN		(3)		// 回転・拡大縮小（スキャンベクタ指定）
#define	SCT_FNC_TABLE		(4)		// パラメータテーブルスキャン 

// SCTのバイト数、パラメータテーブルの1行のバイト数 
#define	SCT_BYTES			(32)
#define	SCT_ROW_BYTES		(8)

// 1つのSCTの先頭から、Fncごとに読むワード数 
static const u32 SCT_WORDS[5] = { 1, 6, 7, 12, 14 };

// word 0 
#define	SCT_FNC_SHIFT		(13)
#define	SCT_V_FLIP			(1 << 9)
#define	SCT_H_FLIP			(1 << 8)
#define	SCT_BANKSEL_MASK	(0x1f)
// word 1 
#define	SCT_CDEN			(1 << 15)
#define	SCT_PDD				(1 << 14)
#define	SCT_ZCMP			(1 << 13)
#define	SCT_ZWEN			(1 << 12)
#define	SCT_CDIDX_SHIFT		(8)
#define	SCT_CDIDX_MASK		(7)
#define	SCT_FLAGSET_SHIFT	(4)
#define	SCT_FLAG_MASK		(0xf)

// Sprite address Hi register 
#define	SCTAH_SCTNO_MASK	(7)			// SCTNO[10..8]
#define	SCTAH_SBNK_SHIFT	(3)
#define	SCTAH_SBNK_MASK		(0x1f)
#define	SCTAH_SCTWDC_SHIFT	(8)			// SCTWDC[10..8]
#define	SCTAH_SCTWDC_MASK	(7)

// 1回の起動で実行できるSCTの最大数（SCTWDC=0）
#define	SCT_COUNT_MAX		(2048)

//--------------------------------------------------------------------------------------------------
// SpriteController
// Desc		: コンストラクタ 
// Param	: レジスタ 
//			: メモリコントローラー（Texture bufferの読み出し）
//			: ラスタライザー（破棄しちゃダメ）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SpriteController::SpriteController(Register *r, MemoryController *mc, IAurRasterizer *rasterizer)
{
	mReg = r;
	mMemCtrl = mc;
	mRasterizer = rasterizer;
	mBusy = false;
	mCdResult = 0;
	mRemain = 0;
	mCycles = 0;
}
//--------------------------------------------------------------------------------------------------
// ~SpriteController
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SpriteController::~SpriteController()
{
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SpriteController::reset()
{
	abort();
}
//--------------------------------------------------------------------------------------------------
// abort
// Desc		: 動作を中断する。割り込み（SPDONE）は立てない 
// Param	: なし 
// Return	: なし 
// CAUTION	: ラスタライザへは、起動の時点で積んである。中断しても、積んだ分は取り消せない 
//--------------------------------------------------------------------------------------------------
void SpriteController::abort()
{
	mBusy = false;
	mCdResult = 0;
	mRemain = 0;
	mCycles = 0;
}
//--------------------------------------------------------------------------------------------------
// onReceiveClock
// Desc		: 使える時間を受け取る。動作中でなければ、貯めない 
// Param	: クロック数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SpriteController::onReceiveClock(u32 cycles)
{
	if (mBusy) {
		mCycles += (s32)cycles;
	}
}
//--------------------------------------------------------------------------------------------------
// process
// Desc		: 定期処理。動作時間を進め、終わったらSBSYを落として、SPDONEを立てる 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SpriteController::process()
{
	if (!mBusy || (mCycles <= 0)) {
		return;
	}
	u32 use = ((u32)mCycles < mRemain) ? (u32)mCycles : mRemain;
	mRemain -= use;
	mCycles -= (s32)use;
	if (mRemain == 0) {
		mBusy = false;
		mCycles = 0;

		// 衝突判定の結果は、CD result registerへORする（ソフトが、起動の前にクリアしておく）。
		// 8フィールドは、registerの順に、0〜3がregister 0、4〜7がregister 1 
		mReg->setReg(C6273_REG_CDRS0, (u16)(mReg->getReg(C6273_REG_CDRS0) | (mCdResult & 0xffff)));
		mReg->setReg(C6273_REG_CDRS1, (u16)(mReg->getReg(C6273_REG_CDRS1) | (mCdResult >> 16)));
		mCdResult = 0;
		mReg->SET_IRQ(C6273_INT_SPDONE);
	}
}
//--------------------------------------------------------------------------------------------------
// kick
// Desc		: Sprite control registerへの書き込み。スプライト描画を起動する。
//			: SCT address Hi registerとSprite control registerから、バンク、SCT番号、個数を取り、
//			: Texture bufferのSCTを、番号順に読む。Fnc.lvlが0のSCTは、飛ばす。
//			: 解釈した結果は、ラスタライザへ積む。動作時間は、読むワード数と画素数から求める 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SpriteController::kick()
{
	// CAUTION	: 動作中の起動は、マニュアルに記述がない。ここでは、無視する。
	// CAUTION	: SBSYは、マニュアルでは、最初の（Fnc.lvlが0でない）SCTを読み終えてから立つが、
	//			: ソフトが起動の直後にSBSYを読むと、まだ立っていないことがある。ここでは、起動から立てる。
	//			: Fnc.lvlが0のSCTだけの起動でも、SBSYは立ち、SPDONEが上がる。
	// CAUTION	: Fnc.lvlが5以上の動作は未定義（マニュアル）。ここでは、0（非表示）として飛ばす。
	// CAUTION	: Texture bufferの範囲外にSCTがあるとき、そこで読むのを終える。それまでの分は有効 
	
	if (mBusy) {
		return;
	}

	const u16 sctah = mReg->getReg(C6273_REG_SCTAH);
	const u16 spctl = mReg->getReg(C6273_REG_SPCTL);
	const u32 bank = (sctah >> SCTAH_SBNK_SHIFT) & SCTAH_SBNK_MASK;
	const u32 sctNo = ((u32)(sctah & SCTAH_SCTNO_MASK) << 8) | (spctl >> 8);
	u32 count = ((u32)((sctah >> SCTAH_SCTWDC_SHIFT) & SCTAH_SCTWDC_MASK) << 8) | (spctl & 0xff);
	if (count == 0) {
		count = SCT_COUNT_MAX;
	}

	// GSTD=1は、PDDにかかわらず、すべて描く。FGST=1（GSTD=0のとき）は、すべて透明にする 
	const u16 mstat = mReg->getReg(C6273_REG_MSTAT);
	const bool gstd = (mstat & C6273_MSTAT_GSTD) != 0;
	const bool fgst = (mstat & C6273_MSTAT_FGST) != 0;
	IPEBus *pe = mMemCtrl->peBus();

	mSprites.clear();
	mRows.clear();
	u32 words = 0;
	u64 pixelClocks = 0;

	// SCTは、バンクの境界を越えて、続けて置いてよい（32byte境界）
	u32 address = (bank << 16) + sctNo * SCT_BYTES;
	for (u32 i = 0; i < count; i++, address += SCT_BYTES) {
		u16 sct[16] = { 0 };
		if (!ReadSct(address, 1, sct)) {
			break;
		}
		u32 fnc = sct[0] >> SCT_FNC_SHIFT;
		words++;
		if ((fnc == SCT_FNC_NONE) || (fnc > SCT_FNC_TABLE)) {
			continue;
		}
		if (!ReadSct(address, SCT_WORDS[fnc], sct)) {
			break;
		}
		words += SCT_WORDS[fnc] - 1;

		IAurRasterizer::SPRITE s;
		s.fnc = (u8)fnc;
		s.hFlip = (sct[0] & SCT_H_FLIP) != 0;
		s.vFlip = (sct[0] & SCT_V_FLIP) != 0;
		s.bank = (u8)(sct[0] & SCT_BANKSEL_MASK);
		s.cden = (sct[1] & SCT_CDEN) != 0;
		s.pdd = gstd ? false : (fgst ? true : ((sct[1] & SCT_PDD) != 0));
		s.zcmp = (sct[1] & SCT_ZCMP) != 0;
		s.zwen = (sct[1] & SCT_ZWEN) != 0;
		s.cdIdx = (u8)((sct[1] >> SCT_CDIDX_SHIFT) & SCT_CDIDX_MASK);
		s.flagSet = (u8)((sct[1] >> SCT_FLAGSET_SHIFT) & SCT_FLAG_MASK);
		s.flagChk = (u8)(sct[1] & SCT_FLAG_MASK);

		// 表示位置は符号つき（Xは10bit、Yは9bit） 
		s.dispX = (s16)(((s32)(sct[2] & 0x3ff) ^ 0x200) - 0x200);
		s.dispY = (s16)(((s32)(sct[3] & 0x1ff) ^ 0x100) - 0x100);
		s.dispW = (u16)((sct[4] & 0xff) + 1);
		s.dispH = (u16)((sct[4] >> 8) + 1);
		s.srcX = (u8)(sct[5] & 0xff);
		s.srcY = (u8)(sct[5] >> 8);

		// Fnc 1は、PE clear Z value registerをZ値にする。Fnc 2以上は、SCTのword 6 
		s.z = (fnc == SCT_FNC_NORMAL) ? pe->clearZ() : sct[6];

		// 通常表示のスキャンは、等倍（XScan = 1.0）で、基準点はパターンの位置 
		s.srcW = s.dispW;
		s.srcH = s.dispH;
		s.xOff = 0;
		s.yOff = 0;
		s.xScan = 256;
		s.yScan = 0;
		s.rowTop = 0;
		if (fnc >= SCT_FNC_SCAN) {
			s.srcW = (u16)((sct[7] & 0xff) + 1);
			s.srcH = (u16)((sct[7] >> 8) + 1);
		}
		if (fnc == SCT_FNC_SCAN) {
			s.xOff = (s16)sct[8];
			s.yOff = (s16)sct[9];
			s.xScan = (s16)sct[10];
			s.yScan = (s16)sct[11];
		}
		bool ok = true;
		if (fnc == SCT_FNC_TABLE) {
			// パラメータテーブルは、表示のY方向の画素数（dispH）行。
			// 1つのスプライトでバンク境界を越えて置けない。16byte境界（下位3bitは0）
			const u32 ptBank = sct[12] & SCTAH_SBNK_MASK;
			const u32 ptOff = sct[13];
			s.rowTop = (u32)mRows.size();
			for (u32 r = 0; r < s.dispH && ok; r++) {
				u16 p[4];
				for (u32 j = 0; j < 4 && ok; j++) {
					const u32 off = (ptOff + r * SCT_ROW_BYTES + j * 2) & 0xffff;
					ok = ReadWord((ptBank << 16) + off, &p[j]);
				}
				if (!ok) {
					break;
				}
				IAurRasterizer::SPRITE_ROW row;
				row.xOff = (s16)p[0];
				row.yOff = (s16)p[1];
				row.xScan = (s16)p[2];
				row.yScan = (s16)p[3];
				mRows.push_back(row);
			}
			words += s.dispH * 4;
		}
		if (!ok) {
			break;
		}
		mSprites.push_back(s);

		// 描画の時間は、表示矩形の全画素。Z比較またはZ書き込みがあれば、1画素が長い 
		const u32 clkPixel = (s.zcmp || s.zwen) ? C6273_CLK_SPRITE_PIXEL_Z : C6273_CLK_SPRITE_PIXEL_NOZ;
		pixelClocks += (u64)s.dispW * s.dispH * clkPixel;
	}

	// Sprite window clipは、起動の時点の値 
	IAurRasterizer::SPRITE_WINDOW window;
	window.left = mReg->getReg(C6273_REG_SPCLIPL);
	window.top = mReg->getReg(C6273_REG_SPCLIPT);
	window.right = mReg->getReg(C6273_REG_SPCLIPR);
	window.bottom = mReg->getReg(C6273_REG_SPCLIPB);
	mCdResult = 0;
	if (!mSprites.empty()) {
		mCdResult = mRasterizer->drawSprites(
			mSprites.data(), (u32)mSprites.size(), mRows.data(), (u32)mRows.size(), window);
	}

	// 動作時間。起動より前に溜まった時間は使わない 
	u64 total = pixelClocks + (u64)words * C6273_CLK_SPRITE_WORD;
	mRemain = (u32)total;
	if (mRemain == 0) {
		mRemain = 1;
	}
	mCycles = 0;
	mBusy = true;
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// ReadWord
// Desc		: Texture bufferから1ワード読む。パックモード（下位8bitが2テクセル）
// Param	: アドレス（バンク x 64KB + バンク内のバイトオフセット）。2バイト境界 
//			: 読んだデータの出力先 
// Return	: 真=読んだ 
//			: 偽=範囲外 
//--------------------------------------------------------------------------------------------------
bool SpriteController::ReadWord(u32 address, u16 *word)
{
	return (mMemCtrl->directRead(address >> 16, true, address & 0xfffe, word));
}
//--------------------------------------------------------------------------------------------------
// ReadSct
// Desc		: SCTの先頭から、指定したワード数を読む 
// Param	: SCTのアドレス 
//			: ワード数 
//			: 出力先 
// Return	: 真=読んだ 
//			: 偽=範囲外 
//--------------------------------------------------------------------------------------------------
bool SpriteController::ReadSct(u32 address, u32 words, u16 *sct)
{
	for (u32 i = 0; i < words; i++) {
		if (!ReadWord(address + i * 2, &sct[i])) {
			return (false);
		}
	}
	return (true);
}

}	// c6273
}	// c62emu

