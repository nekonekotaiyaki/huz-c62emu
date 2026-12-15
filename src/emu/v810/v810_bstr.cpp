//--------------------------------------------------------------------------------------------------
// File		: v810_bstr.cpp
// Desc		: V810 ビットストリング命令
//--------------------------------------------------------------------------------------------------
#include "v810_inst.h"

// レジスタの使いかた（ユーザーズ・マニュアル 5.3 (6)）
//   r26: デスティネーションのワード内ビット・オフセット
//   r27: ソースのワード内ビット・オフセット
//   r28: ビット長 
//   r29: デスティネーションのワード・アドレス
//   r30: ソースのワード・アドレス
//
// 1回の呼び出しで、デスティネーション（検索ではソース）の1ワードぶんだけ処理する。
// 終わっていなければ PC を命令に残す。
// 割り込みはこの間に受け付けられ、RETI で同じ命令から再開する
// （命令を中断する命令。復帰PCは命令自身。表6-2）。レジスタが途中経過をすべて持っている。
//
// サブオペコード（reg1 フィールド）
//   00000 SCH0BSU  00001 SCH0BSD  00010 SCH1BSU  00011 SCH1BSD
//   01000 ORBSU    01001 ANDBSU   01010 XORBSU   01011 MOVBSU
//   01100 ORNBSU   01101 ANDNBSU  01110 XORNBSU  01111 NOTBSU
#define	V810_BSTR_SUB_SEARCH_MASK	(0x1c)		// 000xx は検索
#define	V810_BSTR_SUB_ARITH_MASK	(0x18)		// 01xxx は転送・論理演算
#define	V810_BSTR_SUB_ARITH			(0x08)

// サイクル数
// CAUTION: 表5-12、表5-13 は開始位置や終了位置の条件ごとに値が変わる。
//			ここでは、ワード数に比例する近似にしている
//			（32bitバス・キャッシュ・ウェイト無しの最小値）。
#define	V810_CYCLES_BSTR_SETUP			(26)	// 開始時の準備
#define	V810_CYCLES_BSTR_ARITH_WORD		(6)		// 転送・論理演算の1ワードあたり
#define	V810_CYCLES_BSTR_SEARCH_WORD	(3)		// 検索の1ワードあたり
#define	V810_CYCLES_BSTR_ARITH_ZERO		(14)	// ビット長0（TYPE6）
#define	V810_CYCLES_BSTR_SCH_ZERO_UP	(13)	// ビット長0（SCH0BSU / SCH1BSU）
#define	V810_CYCLES_BSTR_SCH_ZERO_DOWN	(15)	// ビット長0（SCH0BSD / SCH1BSD）

namespace c62emu {
namespace v810 {

// 下位 n ビットのマスク（n = 1-32）
static inline u32 lowMask(u32 n)
{
	return ((n >= 32) ? 0xFFFFFFFFu : ((1u << n) - 1));
}

// 転送・論理演算。ワード単位のビット演算
// sub の bit1-0: 0 OR、1 AND、2 XOR、3 MOV（ソースをそのまま）。bit2: ソースを反転
static inline u32 logic(u32 sub, u32 dst, u32 src)
{
	if (sub & 0x4) {
		src = ~src;
	}
	switch (sub & 0x3) {
	case 0:		return (dst | src);
	case 1:		return (dst & src);
	case 2:		return (dst ^ src);
	default:	return (src);
	}
}

// 転送・論理演算。デスティネーションの1ワードぶんを処理する
static void arith(Context *c, const Decoded *d)
{
	u32 len = c->getReg(28);
	if (len == 0) {
		c->setBstrBusy(false);
		c->setCyc(V810_CYCLES_BSTR_ARITH_ZERO);
		return;
	}

	// 下位2ビット、上位27ビットは使われない
	u32 srcAddr = c->getReg(30) & ~3u;
	u32 srcOfs = c->getReg(27) & 31;
	u32 dstAddr = c->getReg(29) & ~3u;
	u32 dstOfs = c->getReg(26) & 31;

	// このワードに書くビット数
	u32 n = 32 - dstOfs;
	if (n > len) {
		n = len;
	}

	// ソースから n ビットを取り出す（ワードをまたぐことがある）
	u32 avail = 32 - srcOfs;
	u32 bits = c->getBus()->read32(srcAddr) >> srcOfs;
	if (n > avail) {
		bits |= c->getBus()->read32(srcAddr + 4) << avail;
	}
	bits &= lowMask(n);

	// デスティネーションのワードへ、書く範囲だけ反映する
	u32 mask = lowMask(n) << dstOfs;
	u32 oldWord = c->getBus()->read32(dstAddr);
	u32 newWord = logic(d->getReg1() & 0x7, oldWord, bits << dstOfs);
	c->getBus()->write32(dstAddr, (oldWord & ~mask) | (newWord & mask));

	// 位置を進める
	u32 srcPos = srcOfs + n;
	c->setReg(30, srcAddr + 4 * (srcPos >> 5));
	c->setReg(27, srcPos & 31);
	u32 dstPos = dstOfs + n;
	c->setReg(29, dstAddr + 4 * (dstPos >> 5));
	c->setReg(26, dstPos & 31);
	c->setReg(28, len - n);

	// サイクル。再開のときは準備を払わない
	c->setCyc(V810_CYCLES_BSTR_ARITH_WORD + (c->isBstrBusy() ? 0 : V810_CYCLES_BSTR_SETUP));
	if (c->getReg(28) != 0) {
		c->setPc(d->getPc());
		c->setBstrBusy(true);
	}
	else {
		c->setBstrBusy(false);
	}
}

// 検索。ソースの1ワードぶんを処理する。target: 探すビットの値、up: 上位方向へ進むか
static void search(Context *c, const Decoded *d, u32 target, bool up)
{
	u32 len = c->getReg(28);

	// ビット長0。レジスタは変えず、Z=1
	if (len == 0) {
		c->setFlag(V810_PSW_Z, true);
		c->setBstrBusy(false);
		c->setCyc(up ? V810_CYCLES_BSTR_SCH_ZERO_UP : V810_CYCLES_BSTR_SCH_ZERO_DOWN);
		return;
	}

	u32 addr = c->getReg(30) & ~3u;
	u32 ofs = c->getReg(27) & 31;
	u32 word = c->getBus()->read32(addr);
	u32 skipped = 0;
	bool found = false;
	bool crossed = false;	// ワードの境目を越えた（この呼び出しはここまで）

	while (len > 0 && !crossed) {
		u32 bit = (word >> ofs) & 1;
		len--;
		if (bit == target) {
			found = true;
		}
		else {
			skipped++;
		}

		// 次のビットへ。見つかったときも、見つかったビットの次を指す
		if (up) {
			ofs++;
			if (ofs == 32) {
				ofs = 0;
				addr += 4;
				crossed = true;
			}
		}
		else {
			if (ofs == 0) {
				ofs = 31;
				addr -= 4;
				crossed = true;
			}
			else {
				ofs--;
			}
		}
		if (found) {
			break;
		}
	}

	c->setReg(29, c->getReg(29) + skipped);
	c->setReg(28, len);
	c->setReg(30, addr);
	c->setReg(27, ofs);
	c->setFlag(V810_PSW_Z, !found);

	// サイクル。再開のときは準備を払わない
	c->setCyc(V810_CYCLES_BSTR_SEARCH_WORD + (c->isBstrBusy() ? 0 : V810_CYCLES_BSTR_SETUP));
	if (!found && len > 0) {
		c->setPc(d->getPc());
		c->setBstrBusy(true);
	}
	else {
		c->setBstrBusy(false);
	}
}

//--------------------------------------------------------------------------------------------------
// BstrHandler
// Desc		: ビットストリング命令
// Param	: コンテキスト
//			: デコード結果（reg1 がサブオペコード）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void BstrHandler(Context *c, const Decoded *d)
{
	u32 sub = d->getReg1();

	if ((sub >> 1) == 0) {

		// SCH0BSU/SCH0BSD（00000, 00001）
		search(c, d, 0, (sub & 1) == 0);
	}
	else if ((sub >> 1) == 1) {

		// SCH1BSU/SCH1BSD（00010, 00011）
		search(c, d, 1, (sub & 1) == 0);
	}
	else if ((sub & V810_BSTR_SUB_ARITH_MASK) == V810_BSTR_SUB_ARITH) {

		// 転送・論理演算（01000-01111）
		arith(c, d);
	}
	else {

		// CAUTION: 予約のサブオペコード。手元の資料に動作が無いので、不正命令コード例外にしている
		c->raise(V810_EXC_CODE_ILLEGAL, V810_EXC_ADDR_ILLEGAL, d->getPc());
	}
}

}	// v810
}	// c62emu
