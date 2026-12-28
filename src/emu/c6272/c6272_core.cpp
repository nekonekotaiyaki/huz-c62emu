//--------------------------------------------------------------------------------------------------
// File		: c6272_core.cpp
// Desc		: KING コア 
//--------------------------------------------------------------------------------------------------
#include "c6272_core.h"
#include "emu/clock_timing.h"
#include <math.h>

#include <stdio.h>



namespace c62emu {
namespace c6272 {

// 割り込み出力になる、SR の割り込みステータス（D14-D10）。BUSY（D9）は含まない 
#define	C6272_SR_STAT_IRQ_ALL		(0x1f << 10)




//--------------------------------------------------------------------------------------------------
// Core
// Desc		: コンストラクタ 
// Param	: ラスタライザ 
//			: KRレシーバー 
//			: KSレシーバー 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::Core(IKingRasterizer *r, IKbusReceiver *kr, IKbusReceiver *ks)
{
	// 破棄しちゃダメ 
	mRasterizer = r;
	mIrq = nullptr;
	mIrqOut = false;

	mReg = new Register();
	mBus = new Kbus(mReg, kr, ks);
	mBg = new Bg(mReg, mBus, r);
	mDot = 0;
}
//--------------------------------------------------------------------------------------------------
// ~Core
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::~Core()
{
	delete mBg;
	delete mReg;
	delete mBus;
}
//--------------------------------------------------------------------------------------------------
// setIrqLine
// Desc		: 割り込み要求線をつなぐ。今の状態をすぐに伝える
// Param	: 要求線（破棄しない）。nullptr で外す
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::setIrqLine(IIrqLine *irq)
{
	mIrq = irq;
	mIrqOut = ((mReg->readStatusReg() & C6272_SR_STAT_IRQ_ALL) != 0);
	if (mIrq) {
		mIrq->setIrq(mIrqOut);
	}
}
//--------------------------------------------------------------------------------------------------
// attachScsi
// Desc		: SCSI コネクタにターゲットを挿す 
// Param	: ターゲット（破棄しない）
// Return	: true=成功、false=IDが使用済み 
//--------------------------------------------------------------------------------------------------
bool Core::attachScsi(IScsiTarget *target)
{
	return (mBus->attachScsi(target));
}
//--------------------------------------------------------------------------------------------------
// readSR
// Desc		: SR読み出し 
// Param	: 上位か下位か（0=Low、1=High） 
// Return	: レジスタの値 
//--------------------------------------------------------------------------------------------------
u16 Core::readSR(u32 part)
{
	u32 sr = mReg->readStatusReg();
	if (part != 0) {

		// サブコード（D31-D24）を読むと、サブコード割り込みのステータスがクリアされる 
		mReg->CLR_SR_STAT_IRQ_SBCODE();
		UpdateIrq();
		return ((u16)(sr >> 16));
	}

	// ラスター割り込みのステータスは、RINT を下ろしたあとの読み出しでクリアされる。
	// RINT が立っているあいだは、読んでもクリアしない 
	if ((mReg->getReg(C6272_REG_KR_CR) & C6272_KR_CR_RINT) == 0) {
		mReg->CLR_SR_STAT_IRQ_RASTER();
	}
	UpdateIrq();
	return ((u16)(sr & 0xffff));
}
//--------------------------------------------------------------------------------------------------
// writeAR
// Desc		: AR書き込み 
// Param	: 上位か下位か（0=Low、1=High） 
//			: レジスタアドレス 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::writeAR(u32 part, u16 data)
{
	if (part == 0) {
		mReg->writeAddressReg(data);
	}
}
//--------------------------------------------------------------------------------------------------
// readDR
// Desc		: DR読み出し 
// Param	: 上位か下位か（0=Low、1=High） 
// Return	: レジスタの値 
//--------------------------------------------------------------------------------------------------
u16 Core::readDR(u32 part)
{
	u16 data = (part == 0) ? ReadRegL() : ReadRegH();
	UpdateIrq();
	return (data);
}
//--------------------------------------------------------------------------------------------------
// writeDR
// Desc		: DR書き込み 
// Param	: 上位か下位か（0=Low、1=High） 
//			: 値 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::writeDR(u32 part, u16 data)
{
	if (part == 0) {
		WriteRegL(data);
	}
	else {
		WriteRegH(data);
	}
	UpdateIrq();
}

//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::reset()
{
	// クリア。0x00は不定 
	for (s32 i = 0x01; i < 0x62; i++) {
		mReg->setReg(i, 0);
	}

	// ステータスをクリア 
	mReg->clearSR();

	// SCSI（レジスタの初期値は Scsi::reset が持つ。ステータスレジスタをクリアした後に呼ぶ）
	mBus->reset();

	// BG面処理部をリセット 
	mBg->reset();

	// ステータスがクリアされたので、割り込み出力も下げる 
	UpdateIrq();

	// ドットカウンタとラスターカウンタをクリア 
	mDot = 0;
	mReg->setRasterCount(0);

#if C62EMU_DEVICE_TEST
	TestReset();
#endif
}
//--------------------------------------------------------------------------------------------------
// onDotClock
// Desc		: ドットクロック 
// Param	: サイクル数 
// Retuen	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onDotClock(u32 cycles)
{
	mDot += cycles;
	while (mDot >= C62EMU_CLOCK_DCLK_256) {
		mDot -= C62EMU_CLOCK_DCLK_256;

		// BG面処理部（表示期間。K-BUS最優先なので調停なしで先に処理する）
		mBg->onDotClock(C62EMU_CLOCK_DCLK_256);

		// ラスターカウンタを更新 
		SetRaster((u16)(mReg->getRasterCount() + 1));
	}
	UpdateIrq();
}
//--------------------------------------------------------------------------------------------------
// onHsync
// Desc		: 水平同期 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onHsync()
{
#if C62EMU_DEVICE_TEST
	TestHsync();
#endif
	mBg->onHsync();

	// K-BUS調停（KS/KR）。表示期間のBGが済んだあと、帰線期間に1ラスター分を割り当てる。
	// KSの転送間隔（2H/4H/8H/16H）はHSYNC単位なので、ここで1回刻む 
	mBus->process();
	UpdateIrq();
}
//--------------------------------------------------------------------------------------------------
// onVsync
// Desc		: 垂直同期 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onVsync()
{
#if C62EMU_DEVICE_TEST
	TestVsync();
#endif
	mBg->onVsync();

	// ラスターカウンタは VSYNC で戻る（KR の転送開始位置と、ラスター割り込みの基準）
	SetRaster(0);
	UpdateIrq();
}
//--------------------------------------------------------------------------------------------------
// kickVideo
// Desc		: ビデオデータをVCEに流す 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::kickVideo()
{
	if (mRasterizer) {
		mRasterizer->dispatch();
	}
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// UpdateIrq
// Desc		: 割り込み出力を決め直す。SR の割り込みステータスのどれかが立っていれば出す。
//			: 変わったときだけ要求線に伝える。ステータスは K-BUS、SCSI、ラスターなどが変えるので、
//			: Core の入口（レジスタアクセス、ドットクロック、HSYNC、リセット）の最後で呼ぶ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::UpdateIrq()
{
	bool active = ((mReg->readStatusReg() & C6272_SR_STAT_IRQ_ALL) != 0);
	if (active != mIrqOut) {
		mIrqOut = active;
		if (mIrq) {
			mIrq->setIrq(active);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// SetRaster
// Desc		: ラスターカウンタを変える。REG.44 に書いた値と同じになったら、ラスター割り込みのステータスを立てる 
//			: （RINT で許可されているときだけ） 
// Param	: 新しいラスターカウンタの値 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::SetRaster(u16 raster)
{
	mReg->setRasterCount(raster);
	if ((mReg->readRegL(C6272_REG_KR_CR) & C6272_KR_CR_RINT) &&
		(raster == (mReg->readRegL(C6272_REG_KR_RASTER) & C6272_KR_RASTER_MASK))) {
		mReg->SET_SR_STAT_IRQ_RASTER();
	}
}
//--------------------------------------------------------------------------------------------------
// WriteRegL
// Desc		: レジスタ書き込み（下位） 
// Param	: 書き込むデータ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::WriteRegL(u16 data)
{
	u8 ar = mReg->readStatusReg() & C6272_SR_MASK_AR;
	mReg->writeRegL(ar, data);

	// SCSI 
	if (IsScsiReg(ar)) {
		mBus->writeScsiRegL(ar, data);
	}

	// KS 再生モード 
	if (ar == C6272_REG_KS_MODE) {
		mBus->onWriteKsMode(data);
	}

	// BG マイクロプログラムデータ 
	if (ar == C6272_REG_BG_MPDR) {
		mBg->onWriteMicroData(data);
	}

	// WriteKRAM（L/H 関係なくKRAMにアクセスする）
	if (ar == C6272_REG_KRAM_DATA) {
		u32 awr = mReg->getReg(C6272_REG_KRAM_AWR);

		// 書き込み 
		mBus->write((awr >> 31) & 0x1, awr & 0x3ffff, data);

		// 更新 
		s32 offset = ((s32)((awr >> 18) & 0x3ff) << 22) >> 22;
		s32 kaddr = (s32)(awr & 0x1ffff);
		kaddr += offset;
		kaddr &= 0x1ffff;
		mReg->setReg(C6272_REG_KRAM_AWR, (u32)((awr & ~0x1ffff) | kaddr));
	}
}
//--------------------------------------------------------------------------------------------------
// WriteRegH
// Desc		: レジスタ書き込み（上位） 
// Param	: 書き込むデータ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::WriteRegH(u16 data)
{
	u8 ar = mReg->readStatusReg() & C6272_SR_MASK_AR;
	mReg->writeRegH(ar, data);

	// SCSI 
	if (IsScsiReg(ar)) {
		mBus->writeScsiRegH(ar, data);
	}

	// WriteKRAM（L/H 関係なくKRAMにアクセスする）
	if (ar == C6272_REG_KRAM_DATA) {
		u32 awr = mReg->getReg(C6272_REG_KRAM_AWR);

		// 書き込み 
		mBus->write((awr >> 31) & 0x1, awr & 0x3ffff, data);

		// 更新 
		s32 offset = ((s32)((awr >> 18) & 0x3ff) << 22) >> 22;
		s32 kaddr = (s32)(awr & 0x1ffff);
		kaddr += offset;
		kaddr &= 0x1ffff;
		mReg->setReg(C6272_REG_KRAM_AWR, (u32)((awr & ~0x1ffff) | kaddr));
	}
}
//--------------------------------------------------------------------------------------------------
// ReadRegL
// Desc		: レジスタ読み出し（下位） 
// Param	: なし 
// Return	: データ 
//--------------------------------------------------------------------------------------------------
u16 Core::ReadRegL()
{
	u8 ar = mReg->readStatusReg() & C6272_SR_MASK_AR;

	// SCSI（読み出しと書き込みで意味が違うので、Scsi が持つ値を返す）
	if (IsScsiReg(ar)) {
		return (mBus->readScsiRegL(ar));
	}

	// 読むと割り込みステータスがクリアされるレジスタ 
	if (ar == C6272_REG_SCSI_SUBDATA) {
		mReg->CLR_SR_STAT_IRQ_SBCODE();
	}
	else if (ar == C6272_REG_KS_STAT) {
		mReg->CLR_SR_STAT_IRQ_SOUND();

		// 終了・ハーフのビットも、読んだら下ろす（CAUTION: c6272_core.h の説明）
		u16 stat = mReg->readRegL(ar);
		mReg->setReg(ar, 0);
		return (stat);
	}

	// ReadKRAM（L/H 関係なくKRAMにアクセスする）
	if (ar == C6272_REG_KRAM_DATA) {
		u32 arr = mReg->getReg(C6272_REG_KRAM_ARR);

		// 書き込み 
		u16 kdata = mBus->read((arr >> 31) & 0x1, arr & 0x3ffff);
		mReg->writeRegL(ar, kdata);

		// 更新 
		s32 offset = ((s32)((arr >> 18) & 0x3ff) << 22) >> 22;
		s32 kaddr = (s32)(arr & 0x1ffff);
		kaddr += offset;
		kaddr &= 0x1ffff;
		mReg->setReg(C6272_REG_KRAM_ARR, (u32)((arr & ~0x1ffff) | kaddr));
	}

	return (mReg->readRegL(ar));
}
//--------------------------------------------------------------------------------------------------
// ReadRegH
// Desc		: レジスタ読み出し（上位） 
// Param	: なし 
// Return	: データ 
//--------------------------------------------------------------------------------------------------
u16 Core::ReadRegH()
{
	u8 ar = mReg->readStatusReg() & C6272_SR_MASK_AR;

	// SCSI 
	if (IsScsiReg(ar)) {
		return (mBus->readScsiRegH(ar));
	}

	// ReadKRAM（L/H 関係なくKRAMにアクセスする）
	if (ar == C6272_REG_KRAM_DATA) {
		u32 arr = mReg->getReg(C6272_REG_KRAM_ARR);

		// 書き込み 
		u16 kdata = mBus->read((arr >> 31) & 0x1, arr & 0x3ffff);
		mReg->writeRegH(ar, kdata);

		// 更新 
		s32 offset = ((s32)((arr >> 18) & 0x3ff) << 22) >> 22;
		s32 kaddr = (s32)(arr & 0x1ffff);
		kaddr += offset;
		kaddr &= 0x1ffff;
		mReg->setReg(C6272_REG_KRAM_ARR, (u32)((arr & ~0x1ffff) | kaddr));
	}
	
	return (mReg->readRegH(ar));
}

}	// c6272
}	// c62emu
	
