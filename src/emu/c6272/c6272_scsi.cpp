//--------------------------------------------------------------------------------------------------
// File		: c6272_scsi.cpp
// Desc		: KING SCSI インターフェース部
//--------------------------------------------------------------------------------------------------
#include "c6272_scsi.h"
#include "c6272_kbus.h"

#define	C6272_SCSI_DMA_MAX_COUNT	(0x40000)	// バイトカウンタが 0 のときの転送量（256Kバイト）

namespace c62emu {
namespace c6272 {

//--------------------------------------------------------------------------------------------------
// Scsi
// Desc		: コンストラクタ 
// Param	: レジスタ 
//			: K-Bus 
//			: SCSI バス（Kbus が持つ。nullptr で未接続）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Scsi::Scsi(Register *r, Kbus *bus, ScsiBus *scsi)
{
	// 破棄しちゃだめ 
	mReg = r;
	mBus = bus;
	mScsi = scsi;

	reset();
}
//--------------------------------------------------------------------------------------------------
// ~Scsi
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Scsi::~Scsi()
{
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Scsi::reset()
{
	mOdata = 0;
	mIcmd = 0;
	mMode = 0;
	mTcmd = 0;
	mDmaCtl = 0;
	mDmaAddr = 0;
	mDmaCount = 0x3ffff;			// リセット後のREG.0A読み出しは 3FFFFH（資料 2.3.4）
	mDmaRun = false;
	mDmaEnd = false;
	mDmaIrq = false;
	mIrq = false;
	mMismatch = false;
	mHaveLo = false;
	mLo = 0;

	// バスを解放 
	DriveBus();
	UpdateStatus();
}
//--------------------------------------------------------------------------------------------------
// process
// Desc		: 1H進める 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Scsi::process()
{
	// ターゲット側の時間 
	if (mScsi) {
		mScsi->tick();
	}

	// DMA 
	RunDma();
	UpdateStatus();
}
//--------------------------------------------------------------------------------------------------
// readRegL
// Desc		: レジスタ読み出し（D0-15）
// Param	: レジスタ番号 
// Return	: データ 
//--------------------------------------------------------------------------------------------------
u16 Scsi::readRegL(u8 reg)
{
	u16 value = 0;

	switch (reg) {
	case C6272_REG_SCSI_CDATA:
		value = mScsi ? mScsi->data() : 0;
		break;

	case C6272_REG_SCSI_ICMD:
		value = mIcmd;
		break;

	case C6272_REG_SCSI_MODE:
		value = mMode;
		break;

	case C6272_REG_SCSI_TCMD:
		value = mTcmd;
		break;

	case C6272_REG_SCSI_CBSTAT:
		value = CurrentBusStatus();
		break;

	case C6272_REG_SCSI_BUSSTAT: {
		u32 cb = CurrentBusStatus();
		u32 sig = mScsi ? mScsi->signals() : 0;
		bool pm = PhaseMatch();
		if ((mMode & C6272_SCSI_MODE_DMA) && (cb & C6272_SCSI_CBSTAT_REQ) && pm) {
			value |= C6272_SCSI_BUSSTAT_DMAREQ;
		}
		if (mIrq) {
			value |= C6272_SCSI_BUSSTAT_IRQ;
		}
		if (pm) {
			value |= C6272_SCSI_BUSSTAT_PHASE;
		}
		if (sig & C62EMU_SCSI_SIG_ATN) {
			value |= C6272_SCSI_BUSSTAT_ATN;
		}
		if (sig & C62EMU_SCSI_SIG_ACK) {
			value |= C6272_SCSI_BUSSTAT_ACK;
		}
		break;
	}

	case C6272_REG_SCSI_IDATA:
		value = PseudoDmaRead();
		break;

	case C6272_REG_SCSI_IRQRESET:

		// ダミーリードで割り込み要求が下りる 
		mIrq = false;
		value = 0xff;
		break;

	case C6272_REG_SCSI_DMASTART:
		value = (u16)(mDmaAddr & 0xffff);
		break;

	case C6272_REG_SCSI_DMACNT:
		value = (u16)(mDmaCount & 0xffff);
		break;

	case C6272_REG_SCSI_DMACR:

		// DMA END。読むとステータスレジスタの D13 と一緒にクリアされる 
		value = mDmaEnd ? C6272_SCSI_DMASTAT_END : 0;
		mDmaEnd = false;
		mDmaIrq = false;
		break;

	default:
		break;
	}

	UpdateStatus();
	return (value);
}
//--------------------------------------------------------------------------------------------------
// readRegH
// Desc		: レジスタ読み出し（D16-31）
// Param	: レジスタ番号 
// Return	: データ 
//--------------------------------------------------------------------------------------------------
u16 Scsi::readRegH(u8 reg)
{
	u16 value = 0;

	switch (reg) {
	case C6272_REG_SCSI_BUSSTAT:

		// 擬似DMA。D16-D23 がSCSIからCPUへの転送データ（REG.06 と同じ）
		value = PseudoDmaRead();
		break;

	case C6272_REG_SCSI_DMASTART:
		value = (u16)((mDmaAddr >> 16) & 0x3);
		break;

	case C6272_REG_SCSI_DMACNT:
		value = (u16)((mDmaCount >> 16) & 0x3);
		break;

	default:
		break;
	}

	UpdateStatus();
	return (value);
}
//--------------------------------------------------------------------------------------------------
// writeRegL
// Desc		: レジスタ書き込み（D0-15）
// Param	: レジスタ番号 
//			: データ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Scsi::writeRegL(u8 reg, u16 data)
{
	switch (reg) {
	case C6272_REG_SCSI_ODATA:
		mOdata = (u8)data;
		DriveBus();
		break;

	case C6272_REG_SCSI_ICMD: {
		bool rstEdge = !(mIcmd & C6272_SCSI_ICMD_RST) && (data & C6272_SCSI_ICMD_RST);
		mIcmd = (u8)data & (C6272_SCSI_ICMD_RST | C6272_SCSI_ICMD_ACK | C6272_SCSI_ICMD_SEL
			| C6272_SCSI_ICMD_ATN | C6272_SCSI_ICMD_DBUS);
		if (rstEdge) {

			// バスリセット。SCSIブロック割り込み、DMAは中断 
			mIrq = true;
			mDmaRun = false;
			mHaveLo = false;
		}
		DriveBus();
		break;
	}

	case C6272_REG_SCSI_MODE:
		mMode = (u8)data & (C6272_SCSI_MODE_DMA | C6272_SCSI_MODE_SDMA);
		if (!(mMode & C6272_SCSI_MODE_DMA)) {
			mDmaRun = false;
			mHaveLo = false;
		}
		DriveBus();		// S.DMA で -ACK が強制ネゲートされる 
		break;

	case C6272_REG_SCSI_TCMD:
		mTcmd = (u8)data & C6272_SCSI_TCMD_MASK;
		break;

	case C6272_REG_SCSI_DMASEND:

		// START DMA SEND。擬似DMA（CPU→SCSI）はデータを書いた時点で転送する。
		// CAUTION: SCSI→KRAM 以外のDMAは資料にないので、ここでは何もしない 
		break;

	case C6272_REG_SCSI_DMARCV:
		StartDma();
		break;

	case C6272_REG_SCSI_DMASTART:
		mDmaAddr = (mDmaAddr & ~0xffff) | data;
		break;

	case C6272_REG_SCSI_DMACNT:
		mDmaCount = ((mDmaCount & ~0xffff) | data) & ~1;	// LSB は 0 固定 
		break;

	case C6272_REG_SCSI_DMACR:
		mDmaCtl = (u8)data & (C6272_SCSI_DMACR_CS | C6272_SCSI_DMACR_INT | C6272_SCSI_DMACR_EBL);
		if (!(mDmaCtl & C6272_SCSI_DMACR_EBL)) {
			mDmaRun = false;
			mHaveLo = false;
		}
		break;

	default:
		break;
	}

	UpdateStatus();
}
//--------------------------------------------------------------------------------------------------
// writeRegH
// Desc		: レジスタ書き込み（D16-31）
// Param	: レジスタ番号 
//			: データ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Scsi::writeRegH(u8 reg, u16 data)
{
	switch (reg) {
	case C6272_REG_SCSI_DMASEND:

		// 擬似DMA。D16-D23 がCPUからSCSIへの転送データ 
		PseudoDmaWrite((u8)data);
		break;

	case C6272_REG_SCSI_DMASTART:
		mDmaAddr = (mDmaAddr & 0xffff) | ((u32)(data & 0x3) << 16);
		break;

	case C6272_REG_SCSI_DMACNT:
		mDmaCount = (mDmaCount & 0xffff) | ((u32)(data & 0x3) << 16);
		break;

	default:
		break;
	}

	UpdateStatus();
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// CurrentBusStatus
// Desc		: カレントバスステータス（REG.04）
// Param	: なし 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
u8 Scsi::CurrentBusStatus()
{
	u32 sig = mScsi ? mScsi->signals() : 0;
	u8 v = 0;

	if (sig & C62EMU_SCSI_SIG_RST) {
		v |= C6272_SCSI_CBSTAT_RST;
	}
	if (sig & C62EMU_SCSI_SIG_BSY) {
		v |= C6272_SCSI_CBSTAT_BSY;
	}
	if (sig & C62EMU_SCSI_SIG_REQ) {
		v |= C6272_SCSI_CBSTAT_REQ;
	}
	if (sig & C62EMU_SCSI_SIG_MSG) {
		v |= C6272_SCSI_CBSTAT_MSG;
	}
	if (sig & C62EMU_SCSI_SIG_CD) {
		v |= C6272_SCSI_CBSTAT_CD;
	}
	if (sig & C62EMU_SCSI_SIG_IO) {
		v |= C6272_SCSI_CBSTAT_IO;
	}
	if (sig & C62EMU_SCSI_SIG_SEL) {
		v |= C6272_SCSI_CBSTAT_SEL;
	}
	return (v);
}
//--------------------------------------------------------------------------------------------------
// PhaseMatch
// Desc		: バスのフェーズが TCMD と一致しているか 
// Param	: なし 
// Return	: true=一致 
//--------------------------------------------------------------------------------------------------
bool Scsi::PhaseMatch()
{
	u32 phase = (CurrentBusStatus() >> C6272_SCSI_CBSTAT_PHASE_SHIFT) & C6272_SCSI_TCMD_MASK;
	return (phase == (u32)(mTcmd & C6272_SCSI_TCMD_MASK));
}
//--------------------------------------------------------------------------------------------------
// DriveBus
// Desc		: イニシエータの出力をバスに反映する 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Scsi::DriveBus()
{
	if (!mScsi) {
		return;
	}

	u32 sig = 0;
	if (mIcmd & C6272_SCSI_ICMD_RST) {
		sig |= C62EMU_SCSI_SIG_RST;
	}
	if ((mIcmd & C6272_SCSI_ICMD_ACK) && !(mMode & C6272_SCSI_MODE_SDMA)) {
		sig |= C62EMU_SCSI_SIG_ACK;
	}
	if (mIcmd & C6272_SCSI_ICMD_SEL) {
		sig |= C62EMU_SCSI_SIG_SEL;
	}
	if (mIcmd & C6272_SCSI_ICMD_ATN) {
		sig |= C62EMU_SCSI_SIG_ATN;
	}
	mScsi->drive(sig, mOdata, (mIcmd & C6272_SCSI_ICMD_DBUS) != 0);
}
//--------------------------------------------------------------------------------------------------
// PulseAck
// Desc		: ACK を 1 回アサート/ネゲートする（DMA、擬似DMAのハンドシェーク）
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Scsi::PulseAck()
{
	if (!mScsi) {
		return;
	}

	u32 sig = 0;
	if (mIcmd & C6272_SCSI_ICMD_RST) {
		sig |= C62EMU_SCSI_SIG_RST;
	}
	if (mIcmd & C6272_SCSI_ICMD_SEL) {
		sig |= C62EMU_SCSI_SIG_SEL;
	}
	if (mIcmd & C6272_SCSI_ICMD_ATN) {
		sig |= C62EMU_SCSI_SIG_ATN;
	}
	bool dbus = (mIcmd & C6272_SCSI_ICMD_DBUS) != 0;
	mScsi->drive(sig | C62EMU_SCSI_SIG_ACK, mOdata, dbus);
	mScsi->drive(sig, mOdata, dbus);
}
//--------------------------------------------------------------------------------------------------
// PseudoDmaRead
// Desc		: SCSI INPUT データ（REG.06、REG.05 の D16-D23）の読み出し。
//			: 擬似DMAのときは、読み出しが ACK のハンドシェークを兼ねる 
// Param	: なし 
// Return	: データ 
//--------------------------------------------------------------------------------------------------
u8 Scsi::PseudoDmaRead()
{
	u8 d = mScsi ? mScsi->data() : 0;

	if ((mMode & C6272_SCSI_MODE_DMA) && !(mDmaCtl & C6272_SCSI_DMACR_EBL)) {
		if ((CurrentBusStatus() & C6272_SCSI_CBSTAT_REQ) && PhaseMatch()) {
			PulseAck();
		}
	}
	return (d);
}
//--------------------------------------------------------------------------------------------------
// PseudoDmaWrite
// Desc		: 擬似DMAのCPUからSCSIへの書き込み（REG.05 の D16-D23）
// Param	: データ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Scsi::PseudoDmaWrite(u8 data)
{
	if ((mMode & C6272_SCSI_MODE_DMA) && !(mDmaCtl & C6272_SCSI_DMACR_EBL)) {
		if ((CurrentBusStatus() & C6272_SCSI_CBSTAT_REQ) && PhaseMatch()) {
			mOdata = data;
			PulseAck();		// ASSERT DATA BUS（REG.01 BIT0）を立てておくこと 
		}
	}
}
//--------------------------------------------------------------------------------------------------
// StartDma
// Desc		: START DMA イニシエータレシーブ（REG.07 W）。SCSI→KRAM の DMA を始める 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Scsi::StartDma()
{
	if (!(mMode & C6272_SCSI_MODE_DMA) || !(mDmaCtl & C6272_SCSI_DMACR_EBL)) {

		// 擬似DMA（DMA EBL=0）はここでは何も起きない。読み出しのたびに転送する 
		return;
	}

	// カウンタ 0 は 256Kバイト 
	if (mDmaCount == 0) {
		mDmaCount = C6272_SCSI_DMA_MAX_COUNT;
	}
	mHaveLo = false;
	mDmaRun = true;
}
//--------------------------------------------------------------------------------------------------
// RunDma
// Desc		: SCSI→KRAM DMA。1H分を進める 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Scsi::RunDma()
{
	if (!mDmaRun || !mScsi || !mBus) {
		return;
	}

	u32 budget = C6272_SCSI_DMA_BYTES_PER_H;
	while (budget > 0) {

		// ターゲットが REQ を出すまで待つ 
		if (!(CurrentBusStatus() & C6272_SCSI_CBSTAT_REQ)) {
			break;
		}

		// フェーズが変わった。DMA を止めて、SCSIブロック割り込み 
		if (!PhaseMatch()) {
			mIrq = true;
			mMismatch = true;
			mDmaRun = false;
			mHaveLo = false;
			break;
		}

		// 1バイト受け取る 
		u8 b = mScsi->data();
		PulseAck();
		budget--;

		// KRAM には下位バイト、上位バイトの順で、1ワードにして書く 
		if (!mHaveLo) {
			mLo = b;
			mHaveLo = true;
			continue;
		}
		mHaveLo = false;

		u32 page = (mReg->getReg(C6272_REG_KRAM_PAGE) & C6272_KRAM_PAGE_SCP) ? 1 : 0;
		mBus->write((u8)page, mDmaAddr & 0x3ffff, (u16)(mLo | (b << 8)));

		// アドレスはバンク内で回り込む 
		mDmaAddr = (mDmaAddr & 0x20000) | ((mDmaAddr + 1) & 0x1ffff);

		// カウント。残りが 2 バイト以下なら、これで終わり 
		if (mDmaCount <= 2) {
			mDmaCount = 0;
			FinishDma();
			break;
		}
		mDmaCount -= 2;
	}
}
//--------------------------------------------------------------------------------------------------
// FinishDma
// Desc		: DMA 終了 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Scsi::FinishDma()
{
	mDmaRun = false;
	mDmaCtl &= ~C6272_SCSI_DMACR_EBL;	// DMA EBL は自動的に 0 に戻る 
	mDmaEnd = true;						// DMA END は DMA INT に関係なく立つ 
	if (mDmaCtl & C6272_SCSI_DMACR_INT) {
		mDmaIrq = true;
	}
}
//--------------------------------------------------------------------------------------------------
// UpdateStatus
// Desc		: ステータスレジスタ（D13、D14、D16-D23）を更新する 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Scsi::UpdateStatus()
{
	u32 cb = CurrentBusStatus();

	// DMA モード中に、REQ が出ているのにフェーズが違うときは、SCSIブロック割り込み。
	// 割り込みは、一致から不一致に変わったときだけ立てる（REG.07 を読んで下ろしたあとに、同じ状態で再度立たない）
	bool mismatch = (mMode & C6272_SCSI_MODE_DMA) && (cb & C6272_SCSI_CBSTAT_REQ) && !PhaseMatch();
	if (mismatch && !mMismatch) {
		mIrq = true;
	}
	mMismatch = mismatch;

	mReg->SET_SR_SCSI_CBSTAT(cb << 16);

	if (mIrq) {
		mReg->SET_SR_STAT_IRQ_SCSIBK();
	}
	else {
		mReg->CLR_SR_STAT_IRQ_SCSIBK();
	}

	if (mDmaIrq) {
		mReg->SET_SR_STAT_IRQ_SCDMA();
	}
	else {
		mReg->CLR_SR_STAT_IRQ_SCDMA();
	}
}

}	// c6272
}	// c62emu

