//--------------------------------------------------------------------------------------------------
// File		: machine.cpp
// Desc		: エミュレータ本体 
//--------------------------------------------------------------------------------------------------
#include "machine.h"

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
//			: K-PORT の口ごとの設定（KPORT_PORT_COUNT 個。呼び出し側が設定から作る） 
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
	IInput *input,
	const KPORTSETTING *kport)
{
	mDeviceCount = 0;
	mCdrom = nullptr;
	
	// 破棄しない 
	mInput = input;

	// CPU、バス、バスに乗るデバイス。
	// バスが先、次に CPU、次に ITC（CPU に INT を出す）。NMI は NmiOr で合流させて CPU に出す 
	mBus = new bus::Core();
	mCPU = new v810::Core(mBus);
	mITC = new itc::Core(mCPU);
	mNmiOr = new NmiOr(mCPU);
	mTMC = new tmc::Core();
	mKPORT = new kport::Core(input);
	mPIO = new pio::Core();
	mIOC = new ioc::Core();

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
		mCPU,
		mTMC,
		mSB->psg(),
		vce,
		vdcsel,
		mSUP[0],
		mSUP[1],
		mAURORA,
		mKING);

	// デバイスの割り込み出力を、ITC の要求線につなぐ 
	mITC->setNmiLine(mNmiOr->input(NMIOR_INPUT_ITC));
	mPIO->setNmiLine(mNmiOr->input(NMIOR_INPUT_PIO));
	mTMC->setIrqLine(mITC->irqLine(ITC_LINE_TIMER));
	mKPORT->setIrqLine(mITC->irqLine(ITC_LINE_KPORT));
	mSUP[0]->setIrqLine(mITC->irqLine(ITC_LINE_C6270A));
	mSUP[1]->setIrqLine(mITC->irqLine(ITC_LINE_C6270B));
	mKING->setIrqLine(mITC->irqLine(ITC_LINE_C6272));
	mAURORA->setIrqLine(mITC->irqLine(ITC_LINE_C6273));

	// バスに取り付ける 
	mBus->attachReg(bus::BUSDEV_INTERRUPT, mITC);
	mBus->attachReg(bus::BUSDEV_TIMER, mTMC);
	mBus->attachReg(bus::BUSDEV_KPORT, mKPORT);
	mBus->attachReg(bus::BUSDEV_PIO, mPIO);
	// IOC は、拡張バスリセット（0700）とシステム制御（0C00〜）の2つの区画を、1つの口で受ける 
	mBus->attachReg(bus::BUSDEV_EXT_RESET, mIOC);
	mBus->attachReg(bus::BUSDEV_SYSTEM_CTRL, mIOC);
	mBus->setSupArWatch(mIOC);
	mBus->attachReg(bus::BUSDEV_C6230, mSB);
	mBus->attachReg(bus::BUSDEV_C6271, mRAINBOW);
	mBus->attachArDr(bus::BUSDEV_C6261, mNT);
	mBus->attachArDr(bus::BUSDEV_C6270A, mSUP[0]);
	mBus->attachArDr(bus::BUSDEV_C6270B, mSUP[1]);
	mBus->attachArDr(bus::BUSDEV_C6272, mKING);
	mBus->attachReg(bus::BUSDEV_C6273, mAURORA);
	mBus->attachMem(bus::BUSDEV_C6273_TBP, mAURORA->texPacked());
	mBus->attachMem(bus::BUSDEV_C6273_TBU, mAURORA->texUnpacked());

	// K-PORT につなぐ装置 
	for (u32 port = 0; port < KPORT_PORT_COUNT; port++) {
		const KPORTSETTING *set = &kport[port];
		if (set->dev == KPORT_DEV_MULTITAP) {
			mKPORT->setMultitap(port, set->tap, set->taps);
		}
		else {
			mKPORT->setDevice(port, set->dev, set->id);
		}
	}

	// リセットの順。CPU、ITC が先（デバイスは、リセットで要求線を下げる） 
	AddDevice(mCPU);
	AddDevice(mITC);
	AddDevice(mTMC);
	AddDevice(mKPORT);
	AddDevice(mPIO);
	AddDevice(mIOC);
}
//--------------------------------------------------------------------------------------------------
// pioHost
// Desc		: PIO のホスト側の口を返す。デバッガ（ホスト側のアプリ）が、線を動かすために使う 
// Param	: なし 
// Return	: ホスト側の口（Machine が持つ。破棄しない） 
//--------------------------------------------------------------------------------------------------
IPioHost *Machine::pioHost()
{
	return (mPIO);
}
//--------------------------------------------------------------------------------------------------
// ~Machine
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Machine::~Machine()
{
	delete mIOC;
	delete mPIO;
	delete mKPORT;
	delete mTMC;
	delete mSB;
	delete mSUP[0];
	delete mSUP[1];
	delete mKING;
	delete mRAINBOW;
	delete mAURORA;
	delete mNT;
	delete mCdrom;

	// 要求線とバスは、つながっているデバイスより後 
	delete mNmiOr;
	delete mITC;
	delete mCPU;
	delete mBus;
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Machine::reset()
{
	for (u32 i = 0; i < mDeviceCount; i++) {
		mDevice[i]->reset();
	}

	mNT->reset();
	mSUP[0]->reset();
	mSUP[1]->reset();
	mAURORA->reset();
	mRAINBOW->reset();
	mKING->reset();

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
	// NTが最初 
	mNT->process();

	// 後のもの 
	mSB->process();
}
//--------------------------------------------------------------------------------------------------
// setRom
// Desc		: ROMイメージを設定する。ファイルのことは知らない（読むのは呼び出し側）。
//			: バスにコピーを持つので、呼び出し後は data を捨ててよい。リセットの前に呼ぶ 
// Param	: イメージ 
//			: サイズ（バイト）。2のべき乗に切り上げ、足りない分は0xFFで埋める 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Machine::setRom(const u8 *data, u32 size)
{
	mBus->setRom(data, size);
}
//--------------------------------------------------------------------------------------------------
// attachCdrom
// Desc		: CD-ROM ドライブを、KING の SCSI につなぐ。1度だけ、リセットの前に呼ぶ 
// Param	: 入っているディスク（破棄しない）。nullptr なら、空のドライブ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Machine::attachCdrom(ICdMedia *media)
{
	if (mCdrom) {
		return;
	}
	mCdrom = new scsi::Cdrom(SCSI_CDROM_ID, media);
	mCdrom->setAudioOut(mSB->lineIn());
	mKING->attachScsi(mCdrom);
	AddDevice(mCdrom);
}
//--------------------------------------------------------------------------------------------------
// setCdromSpeed
// Desc		: CD を読む速さを決める。呼ばなければ、待たずに答える 
// Param	: 倍速。0 なら、待たない 
//			: 頭を、すぐ近くに動かす時間（ミリ秒）
//			: 端から端まで動かす時間（ミリ秒）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Machine::setCdromSpeed(u32 speed, u32 seekMin, u32 seekMax)
{
	if (mCdrom) {
		mCdrom->setSpeed(speed, seekMin, seekMax);
	}
}
//--------------------------------------------------------------------------------------------------
// changeDisc
// Desc		: ディスクを入れ替える。動いている途中で呼んでよい。演奏中の音は止まる 
// Param	: ディスク（破棄しない）。nullptr なら、取り出す 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Machine::changeDisc(ICdMedia *media)
{
	if (mCdrom) {
		mCdrom->setMedia(media);
	}
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// AddDevice
// Desc		: reset() で呼ぶデバイスを、順番に登録する 
// Param	: デバイス 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Machine::AddDevice(IDevice *device)
{
	if (device && mDeviceCount < MACHINE_DEVICE_MAX) {
		mDevice[mDeviceCount] = device;
		mDeviceCount++;
	}
}

}	// c62emu

