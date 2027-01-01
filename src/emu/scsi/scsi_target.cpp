//--------------------------------------------------------------------------------------------------
// File		: scsi_target.cpp
// Desc		: SCSI ターゲット基底
//--------------------------------------------------------------------------------------------------
#include "scsi_target.h"
#include <string.h>

namespace c62emu {
namespace scsi {

//--------------------------------------------------------------------------------------------------
// Target
// Desc		: コンストラクタ
// Param	: SCSI ID (0-7)
// Return	: なし
//--------------------------------------------------------------------------------------------------
Target::Target(u8 id)
{
	mId = id & 7;
	Target::reset();
}
//--------------------------------------------------------------------------------------------------
// ~Target
// Desc		: デストラクタ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
Target::~Target()
{
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット（バスフリーに戻る）
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Target::reset()
{
	mPhase = PHASE_BUS_FREE;
	mNextPhase = PHASE_STATUS;
	mBsy = false;
	mReq = false;
	mAckSeen = false;
	mLastSig = 0;
	mCdbPos = 0;
	mCdbLen = 0;
	mInPos = 0;
	mInFill = 0;
	mInRemain = 0;
	mOutPos = 0;
	mOutLen = 0;
	mStatus = SCSI_STATUS_GOOD;
	mDelay = 0;
	mWaitDelay = false;
	mMsg = 0;
	mMsgReturn = PHASE_COMMAND;
}
//--------------------------------------------------------------------------------------------------
// process
// Desc		: 1H進める
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Target::process()
{
	if (mWaitDelay) {
		if (mDelay > 0) {
			mDelay--;
		}
		if (mDelay == 0) {
			mWaitDelay = false;
			AssertReq();
		}
	}
}
//--------------------------------------------------------------------------------------------------
// driveSignals
// Desc		: バスに出す制御線
// Param	: なし
// Return	: C62EMU_SCSI_SIG_xxx の OR
//--------------------------------------------------------------------------------------------------
u32 Target::driveSignals() const
{
	if (!mBsy) {
		return (0);
	}

	u32 sig = C62EMU_SCSI_SIG_BSY;
	if (mReq) {
		sig |= C62EMU_SCSI_SIG_REQ;
	}
	switch (mPhase) {
	case PHASE_COMMAND:
		sig |= C62EMU_SCSI_SIG_CD;
		break;
	case PHASE_DATA_IN:
		sig |= C62EMU_SCSI_SIG_IO;
		break;
	case PHASE_STATUS:
		sig |= C62EMU_SCSI_SIG_CD | C62EMU_SCSI_SIG_IO;
		break;
	case PHASE_MESSAGE_IN:
		sig |= C62EMU_SCSI_SIG_MSG | C62EMU_SCSI_SIG_CD | C62EMU_SCSI_SIG_IO;
		break;
	case PHASE_MESSAGE_OUT:
		sig |= C62EMU_SCSI_SIG_MSG | C62EMU_SCSI_SIG_CD;
		break;
	default:
		break;
	}
	return (sig);
}
//--------------------------------------------------------------------------------------------------
// driveData
// Desc		: バスに出すデータ（ターゲット→イニシエータのフェーズだけ駆動する）
// Param	: なし
// Return	: データ
//--------------------------------------------------------------------------------------------------
u8 Target::driveData() const
{
	if (!mBsy) {
		return (0);
	}
	switch (mPhase) {
	case PHASE_DATA_IN:
		return ((mInPos < mInFill) ? mInBuf[mInPos] : 0);
	case PHASE_STATUS:
		return (mStatus);
	case PHASE_MESSAGE_IN:
		return (0x00);		// COMMAND COMPLETE
	default:
		break;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// onBusChanged
// Desc		: バスの状態が変わった
// Param	: 制御線
//			: データ
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Target::onBusChanged(u32 sig, u8 data)
{
	mLastSig = sig;

	// バスリセット
	if (sig & C62EMU_SCSI_SIG_RST) {
		if (mBsy || (mPhase != PHASE_BUS_FREE)) {
			reset();
		}
		return;
	}

	switch (mPhase) {
	case PHASE_BUS_FREE:

		// セレクション。SEL のみアサート、BSY と I/O はネゲート、データバスに自分の ID がある。
		// CAUTION: アービトレーションとリセレクトは資料にあるとおり非対応
		if ((sig & C62EMU_SCSI_SIG_SEL)
		&& !(sig & C62EMU_SCSI_SIG_BSY)
		&& !(sig & C62EMU_SCSI_SIG_IO)
		&& (data & (1 << mId))) {
			mBsy = true;
			mPhase = PHASE_SELECTION;
		}
		break;

	case PHASE_SELECTION:

		// SEL が落ちたら選択完了。ATN があればメッセージアウトを先に受ける
		if (!(sig & C62EMU_SCSI_SIG_SEL)) {
			mMsgReturn = PHASE_COMMAND;
			EnterPhase((sig & C62EMU_SCSI_SIG_ATN) ? PHASE_MESSAGE_OUT : PHASE_COMMAND);
		}
		break;

	default:
		Handshake(sig, data);
		break;
	}
}
//--------------------------------------------------------------------------------------------------
// protected
//--------------------------------------------------------------------------------------------------
// respondData
// Desc		: 小さな応答を送る
// Param	: データ
//			: バイト数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Target::respondData(const u8 *buf, u32 len)
{
	if (len > SCSI_TARGET_BUF_SIZE) {
		len = SCSI_TARGET_BUF_SIZE;
	}
	memcpy(mInBuf, buf, len);
	mInPos = 0;
	mInFill = len;
	mInRemain = 0;
	mStatus = SCSI_STATUS_GOOD;
	mNextPhase = (len > 0) ? PHASE_DATA_IN : PHASE_STATUS;
}
//--------------------------------------------------------------------------------------------------
// startDataIn
// Desc		: データインを開始する（refillDataIn で補充）
// Param	: 総バイト数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Target::startDataIn(u32 total)
{
	mInPos = 0;
	mInFill = 0;
	mInRemain = total;
	mStatus = SCSI_STATUS_GOOD;
	mNextPhase = (total > 0) ? PHASE_DATA_IN : PHASE_STATUS;
}
//--------------------------------------------------------------------------------------------------
// startDataOut
// Desc		: データアウトを開始する
// Param	: バイト数
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Target::startDataOut(u32 len)
{
	if (len > SCSI_TARGET_OUT_MAX) {
		len = SCSI_TARGET_OUT_MAX;
	}
	mOutPos = 0;
	mOutLen = len;
	mStatus = SCSI_STATUS_GOOD;
	mNextPhase = (len > 0) ? PHASE_DATA_OUT : PHASE_STATUS;
}
//--------------------------------------------------------------------------------------------------
// finish
// Desc		: データなしでステータスへ
// Param	: ステータス
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Target::finish(u8 status)
{
	mInPos = 0;
	mInFill = 0;
	mInRemain = 0;
	mStatus = status;
	mNextPhase = PHASE_STATUS;
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// Handshake
// Desc		: REQ/ACK ハンドシェーク
// Param	: 制御線
//			: データ
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Target::Handshake(u32 sig, u8 data)
{
	bool ack = (sig & C62EMU_SCSI_SIG_ACK) != 0;

	if (mReq && ack) {

		// イニシエータが ACK を返した。REQ を落とす
		mReq = false;
		mAckSeen = true;
		OnByte(data);
	}
	else if (!mReq && mAckSeen && !ack) {

		// ACK が落ちた。次へ
		mAckSeen = false;
		AfterByte();
	}
}
//--------------------------------------------------------------------------------------------------
// OnByte
// Desc		: 1バイト転送された（ACK アサート時）
// Param	: データバス
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Target::OnByte(u8 data)
{
	switch (mPhase) {
	case PHASE_COMMAND:
		mCdb[mCdbPos++] = data;
		if (mCdbPos == 1) {
			mCdbLen = CdbLength(data);
		}
		if (mCdbPos >= mCdbLen) {

			// コマンド完了。サブクラスが次のフェーズを決める
			mNextPhase = PHASE_STATUS;
			mStatus = SCSI_STATUS_GOOD;
			onCommand(mCdb, mCdbLen);
		}
		break;

	case PHASE_DATA_OUT:
		if (mOutPos < mOutLen) {
			mOutBuf[mOutPos++] = data;
		}
		break;

	case PHASE_MESSAGE_OUT:
		mMsg = data;
		break;

	default:
		break;
	}
}
//--------------------------------------------------------------------------------------------------
// AfterByte
// Desc		: ACK が落ちた。次のバイトまたは次のフェーズへ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Target::AfterByte()
{
	switch (mPhase) {
	case PHASE_MESSAGE_OUT:

		// ABORT（06h）。バスフリーになって、メッセージに応答したことを示す（資料 SCSICMD.TXT）
		if (mMsg == 0x06) {
			mInRemain = 0;
			mInPos = 0;
			mInFill = 0;
			mBsy = false;
			mReq = false;
			mPhase = PHASE_BUS_FREE;
			break;
		}

		// BUS DEVICE RESET（0Ch）
		if (mMsg == 0x0c) {
			reset();
			break;
		}

		// ATN が残っていれば続けて受ける。落ちていれば元のフェーズに戻る
		if (mLastSig & C62EMU_SCSI_SIG_ATN) {
			AssertReq();
		}
		else {
			EnterPhase(mMsgReturn);
		}
		break;

	case PHASE_COMMAND:
		if (mCdbPos >= mCdbLen) {
			EnterPhase(mNextPhase);
		}
		else {
			AssertReq();
		}
		break;

	case PHASE_DATA_IN:

		// データは ACK が落ちるまでバスに出し続ける。ここで次のバイトへ進める 
		mInPos++;
		if (mInPos >= mInFill) {
			if (mInRemain == 0) {
				EnterPhase(PHASE_STATUS);
				break;
			}

			// ブロックの境目で ATN を見る。あればメッセージアウトへ（READ の中断）
			if (mLastSig & C62EMU_SCSI_SIG_ATN) {
				mMsgReturn = PHASE_DATA_IN;
				EnterPhase(PHASE_MESSAGE_OUT);
				break;
			}
			if (!LoadDataIn()) {

				// 補充できない（読み出しエラー）
				mStatus = SCSI_STATUS_CHECK_CONDITION;
				EnterPhase(PHASE_STATUS);
				break;
			}

			// 次のブロックが、まだ読めていない
			if (mDelay > 0) {
				mWaitDelay = true;
				break;
			}
		}
		AssertReq();
		break;

	case PHASE_DATA_OUT:
		if (mOutPos >= mOutLen) {
			onDataOut(mOutBuf, mOutLen);
			EnterPhase(PHASE_STATUS);
		}
		else {
			AssertReq();
		}
		break;

	case PHASE_STATUS:
		EnterPhase(PHASE_MESSAGE_IN);
		break;

	case PHASE_MESSAGE_IN:

		// コマンド完了。バスフリーに戻る
		mBsy = false;
		mReq = false;
		mPhase = PHASE_BUS_FREE;
		break;

	default:
		break;
	}
}
//--------------------------------------------------------------------------------------------------
// EnterPhase
// Desc		: フェーズに入る
// Param	: フェーズ
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Target::EnterPhase(Phase p)
{
	mPhase = p;
	mReq = false;

	switch (p) {
	case PHASE_COMMAND:
		mCdbPos = 0;
		mCdbLen = 0;
		break;

	case PHASE_DATA_IN:

		// 先頭のデータを用意する。待ち時間があれば、終わるまで REQ を出さない
		if ((mInPos >= mInFill) && (mInRemain > 0)) {
			if (!LoadDataIn()) {
				mStatus = SCSI_STATUS_CHECK_CONDITION;
				EnterPhase(PHASE_STATUS);
				return;
			}
		}
		if (mDelay > 0) {
			mWaitDelay = true;
			return;
		}
		break;

	default:
		break;
	}
	AssertReq();
}
//--------------------------------------------------------------------------------------------------
// AssertReq
// Desc		: REQ をアサートする
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Target::AssertReq()
{
	mReq = true;
}
//--------------------------------------------------------------------------------------------------
// LoadDataIn
// Desc		: データインのバッファを補充する
// Param	: なし
// Return	: true=補充した
//--------------------------------------------------------------------------------------------------
bool Target::LoadDataIn()
{
	u32 cap = SCSI_TARGET_BLOCK_SIZE;
	if (cap > mInRemain) {
		cap = mInRemain;
	}
	u32 n = refillDataIn(mInBuf, cap);
	if ((n == 0) || (n > cap)) {
		return (false);
	}
	mInPos = 0;
	mInFill = n;
	mInRemain -= n;
	return (true);
}
//--------------------------------------------------------------------------------------------------
// CdbLength
// Desc		: コマンドの長さ（グループコードから決める）
// Param	: オペレーションコード
// Return	: バイト数
// CAUTION	: グループ 3,4,7 を 6 バイトとする表は、有志の PC-FXGA 用 DLL（PCFXSCSI_CommandPhases）の
//			  もの。グループ 6（C0h〜DFh、NEC 固有の D2h〜DEh）は 10 バイト。資料にはこの表がない
//--------------------------------------------------------------------------------------------------
u32 Target::CdbLength(u8 op)
{
	static const u32 len[8] = { 6, 10, 10, 6, 6, 12, 10, 6 };
	return (len[(op >> 5) & 7]);
}

}	// scsi
}	// c62emu
