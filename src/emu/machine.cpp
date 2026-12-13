//--------------------------------------------------------------------------------------------------
// File		: machine.cpp
// Desc		: エミュレータ本体 
//--------------------------------------------------------------------------------------------------
#include "machine.h"

// c6272::Core::reset / c6261::Core::reset と同じ値にする 
#define	C62EMU_KING_RAINBOW_TEST	(1)

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// Machine
// Desc		: コンストラクタ 
// Param	: ビデオカラーエンコーダーインターフェース 
//			: Vdcセレクターインターフェース 
//			: 7UPA ラスタライザインターフェース 
//			: 7UPB ラスタライザインターフェース 
//			: AURORA ラスタライザインターフェース 
//			: KING ラスタライザインターフェース 
//			: RAINBOW ラスタライザインターフェース 
//			: SOUNDBOX インターフェース 
//			: 入力インターフェース 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Machine::Machine(
	IVce *vce,
	IVdcSelector *vdcsel,
	IRasterizer *supa,
	IRasterizer *supb,
	IRasterizer *aur,
	IRasterizer *king,
	IRasterizer *rain,
	ISoundBox *sb,
	IInput *input)
{
	// パッド入力 
	mInput = input;

	// SoundBox
	mSB = new c6230::Core(sb);

	// ビデオデバイス 
	mSUP[0] = new c6270::Core(static_cast<ISupRasterizer*>(supa));
	mSUP[1] = new c6270::Core(static_cast<ISupRasterizer*>(supb));
	mAURORA = new c6273::Core(static_cast<IAurRasterizer*>(aur));

	// RAINBOW は K-BUS(KR) のレシーバーとして KING に接続する。VSYNC などは入らない 
	mRAINBOW = new c6271::Core(static_cast<IRainRasterizer*>(rain));
	mKING = new c6272::Core(static_cast<IKingRasterizer*>(king), mRAINBOW, mSB->adpcm());

	// アタッチ 
	vce->attachVideoDevice(
		vdcsel,
		static_cast<IKingRasterizer*>(king),
		static_cast<IRainRasterizer*>(rain));

	// New鉄観音 
	mNT = new c6261::Core(
		nullptr,
		mSB->psg(),
		vce,
		vdcsel,
		mSUP[0],
		mSUP[1],
		mAURORA,
		mKING);
}
//--------------------------------------------------------------------------------------------------
// ~Machine
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Machine::~Machine()
{
	delete mSB;
	delete mSUP[0];
	delete mSUP[1];
	delete mKING;
	delete mRAINBOW;
	delete mAURORA;
	delete mNT;
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Machine::reset()
{
	mNT->reset();
	mSUP[0]->reset();
	mSUP[1]->reset();
	mAURORA->reset();
	mRAINBOW->reset();
	mKING->reset();

#if C62EMU_KING_RAINBOW_TEST == 1
	// RAINBOW テスト。アプリの init_rainbow に相当（c6272::Core::reset の KR 設定とセット）
	//   SRT=1 でリセット解除。解除は次の -HSYNC なので、1 ラスターぶん進めてから、ほかのレジスタを書く 
	//   NRY=0x80、NRU=NRV=0x00（黒）、FTS=1（ブロックノイズフィルタ）
	mRAINBOW->write(C6271_REG_CR * 2, C6271_CR_SRT);
	mRAINBOW->onTick(nullptr);
	mRAINBOW->write(C6271_REG_NRLY * 2, 0x80);
	mRAINBOW->write(C6271_REG_NRLU * 2, 0x00);
	mRAINBOW->write(C6271_REG_NRLV * 2, 0x00);

	mRAINBOW->write(C6271_REG_SCROLL * 2, 0x7f);		// 下位
	mRAINBOW->write(C6271_REG_SCROLL * 2 + 1, 0x00);	// 上位
	//mRAINBOW->write(C6271_REG_CR * 2, C6271_CR_SRT | C6271_CR_FTS);
	mRAINBOW->write(C6271_REG_CR * 2, C6271_CR_SRT);
	//mRAINBOW->write(C6271_REG_CR * 2, C6271_CR_SRT | C6271_CR_CHR);
#endif
	mSB->reset();
}
//--------------------------------------------------------------------------------------------------
// run
// Desc		: エミュレーション処理 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Machine::run()
{
#if C62EMU_KING_RAINBOW_TEST == 1
	// RAINBOW のスクロールテスト。フレームごとに SCX を進める（9bit の 2 の補数）
	static u32 scx = 0;
	scx = (scx + 1) & 0x1ff;
	mRAINBOW->write(C6271_REG_SCROLL * 2, (u8)(scx & 0xff));
	mRAINBOW->write(C6271_REG_SCROLL * 2 + 1, (u8)(scx >> 8));
#endif

	// NTが最初 
	mNT->process();

	// 後のもの 
	mSB->process();
}

}	// c62emu

