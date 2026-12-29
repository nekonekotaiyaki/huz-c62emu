//--------------------------------------------------------------------------------------------------
// File		: test_c6230.cpp
// Desc		: HuC6230 ADPCM チャンネルと、PCM入力（CD-DA）の単体テスト。データは、テストの中で作る
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include "emu/c6230/c6230_adp_chan.h"
#include "emu/c6230/c6230_linein.h"

using namespace c62emu;
using namespace c62emu::c6230;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

//--------------------------------------------------------------------------------------------------
// Feed
// Desc		: 同じワードを続けて送り、最後の出力を返す（32kHz）
// Param	: チャンネル 
//			: ワード（4サンプル）
//			: 回数 
// Return	: 最後の出力 
//--------------------------------------------------------------------------------------------------
static s32 Feed(AdpChannel *ch, u16 word, s32 count)
{
	s16 out[2] = {0, 0};
	for (s32 i = 0; i < count; i++) {
		ch->process(true, word, out);
		ch->process(false, 0, out);
		ch->process(false, 0, out);
	}
	return (out[1]);
}
//--------------------------------------------------------------------------------------------------
// testSwing
// Desc		: リセットのあと、上にも下にも、同じだけ振れる 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
static void testSwing()
{
	puts("swing");
	AdpChannel up, down;
	up.reset();
	down.reset();

	// 上がる向き（7）と、下がる向き（FH）。小さいうちは、符号が違うだけ 
	s32 u = Feed(&up, 0x7777, 1);
	s32 d = Feed(&down, 0xffff, 1);
	CHECK(u > 0);
	CHECK((u + d) >= -16 && (u + d) <= 16);

	// 送り続けると、12bitの両端で止まる 
	u = Feed(&up, 0x7777, 100);
	d = Feed(&down, 0xffff, 100);
	CHECK(u == 0x7ff0);
	CHECK(d == -0x8000);
}
//--------------------------------------------------------------------------------------------------
// Play
// Desc		: 同じ値のフレームを送り、最後の出力を返す 
// Param	: PCM入力 
//			: フレーム数 
// Return	: 最後の出力（L） 
//--------------------------------------------------------------------------------------------------
static s32 Play(LineIn *in, u32 frames)
{
	const s16 pcm[2] = {10230, -10230};
	s32 last = 0;
	for (u32 i = 0; i < frames; i++) {
		in->writeCdAudio(pcm, 1);
		last = in->frames()[0];
		in->clearFrames();
	}
	return (last);
}
//--------------------------------------------------------------------------------------------------
// testPcmVolume
// Desc		: PCM入力ボリューム（R15、R16）。音量と、変わるのにかかる時間はマニュアルの表のとおり 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
static void testPcmVolume()
{
	puts("pcm volume");
	Register reg;
	for (u8 i = 0; i < 0x17; i++) {
		reg.setReg(i, 0);
	}
	LineIn in(&reg);
	in.reset();

	// 最初は無音 
	CHECK(Play(&in, 1000) == 0);

	// 音が来ていない間に変えれば、すぐ効く。上げるときは 16n+15、下げるときは 16n 
	reg.setReg(C6230_REG_PCM_VOLL, 0x3d);
	in.settleVolume();
	CHECK(Play(&in, 1) == 9910);
	reg.setReg(C6230_REG_PCM_VOLL, 0x20);
	in.settleVolume();
	CHECK(Play(&in, 1) == 5120);
	reg.setReg(C6230_REG_PCM_VOLL, 0x3f);
	in.settleVolume();
	CHECK(Play(&in, 1) == 10230);

	// 3FH → 00H は 7.53ms = 332 フレーム 
	reg.setReg(C6230_REG_PCM_VOLL, 0);
	CHECK(Play(&in, 325) > 0);
	CHECK(Play(&in, 10) == 0);

	// R は別のレジスタ。使わない上の2ビットは無視する 
	reg.setReg(C6230_REG_PCM_VOLR, 0xff);
	in.settleVolume();
	const s16 pcm[2] = {1000, 2000};
	in.writeCdAudio(pcm, 1);
	CHECK(in.frames()[0] == 0);
	CHECK(in.frames()[1] == 2000);
}
//--------------------------------------------------------------------------------------------------
// main
// Desc		: エントリーポイント 
// Param	: なし 
// Return	: 失敗した数 
//--------------------------------------------------------------------------------------------------
int main()
{
	testSwing();
	testPcmVolume();
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail);
}
