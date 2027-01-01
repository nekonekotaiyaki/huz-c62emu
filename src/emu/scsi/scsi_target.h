//--------------------------------------------------------------------------------------------------
// File		: scsi_target.h
// Desc		: SCSI ターゲット基底（バスフェーズと REQ/ACK ハンドシェークを持つ）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SCSI_TARGET_H__
#define	__C62EMU_SCSI_TARGET_H__

#include "common/types.h"
#include "interface/iscsitarget.h"

#define	SCSI_STATUS_GOOD			(0x00)
#define	SCSI_STATUS_CHECK_CONDITION	(0x02)

#define	SCSI_TARGET_BUF_SIZE		(4096)	// データインのバッファ（小さな応答の最大）
#define	SCSI_TARGET_BLOCK_SIZE		(2048)	// データインの補充単位。ATN はこの単位（ブロック）で監視する
#define	SCSI_TARGET_CDB_MAX			(16)
#define	SCSI_TARGET_OUT_MAX			(256)	// データアウトの最大バイト数 

namespace c62emu {
namespace scsi {

class Target : public IScsiTarget {
public:
	Target(u8 id);
	virtual ~Target();

	// IScsiTarget（IDevice::process は 1H）
	virtual void reset() override;
	virtual void process() override;
	virtual u8 scsiId() const override { return mId; }
	virtual u32 driveSignals() const override;
	virtual u8 driveData() const override;
	virtual void onBusChanged(u32 sig, u8 data) override;

protected:
	// サブクラスが実装する。コマンドを受け取ったら、次のうち「ちょうど1つ」を呼ぶこと。
	//   respondData / startDataIn / startDataOut / finish
	virtual void onCommand(const u8 *cdb, u32 len) = 0;

	// データアウトを受け取り終えた 
	virtual void onDataOut(const u8 * /*buf*/, u32 /*len*/) { }

	// データインの補充。cap バイトまで buf に書き、書いた数を返す。0 は異常 
	virtual u32 refillDataIn(u8 * /*buf*/, u32 /*cap*/) { return 0; }

	// コマンドへの応答 
	void respondData(const u8 *buf, u32 len);	// 小さな応答。送り終えたら GOOD 
	void startDataIn(u32 total);				// refillDataIn で補充しながら total バイト送る 
	void startDataOut(u32 len);					// len バイト受け取る 
	void finish(u8 status);						// データなしでステータスへ 

	// 次にREQを出すまでの待ち（1H単位）。refillDataIn の中で呼ぶと、そのブロックの先頭で待つ 
	void setDelay(u32 h) { mDelay = h; }

private:
	enum Phase {
		PHASE_BUS_FREE = 0,
		PHASE_SELECTION,
		PHASE_MESSAGE_OUT,
		PHASE_COMMAND,
		PHASE_DATA_IN,
		PHASE_DATA_OUT,
		PHASE_STATUS,
		PHASE_MESSAGE_IN
	};

	void Handshake(u32 sig, u8 data);
	void OnByte(u8 data);		// ACK が立った（1バイト転送された）
	void AfterByte();			// ACK が落ちた（次のバイトまたは次のフェーズへ）
	void EnterPhase(Phase p);
	void AssertReq();
	bool LoadDataIn();
	static u32 CdbLength(u8 op);

	u8		mId;
	Phase	mPhase;
	Phase	mNextPhase;		// コマンド完了後に入るフェーズ 
	bool	mBsy;
	bool	mReq;
	bool	mAckSeen;
	u32		mLastSig;

	u8		mCdb[SCSI_TARGET_CDB_MAX];
	u32		mCdbPos;
	u32		mCdbLen;

	u8		mInBuf[SCSI_TARGET_BUF_SIZE];
	u32		mInPos;			// バッファ内の読み出し位置 
	u32		mInFill;		// バッファに入っているバイト数 
	u32		mInRemain;		// まだバッファに入れていないバイト数 

	u8		mOutBuf[SCSI_TARGET_OUT_MAX];
	u32		mOutPos;
	u32		mOutLen;

	u8		mStatus;
	u32		mDelay;			// 残り待ち時間(H)
	bool	mWaitDelay;		// 待ち時間が終わるまで REQ を出さない 
	u8		mMsg;			// 直近に受け取ったメッセージ 
	Phase	mMsgReturn;		// メッセージアウトのあとに戻るフェーズ 
};

}	// scsi
}	// c62emu

#endif	// __C62EMU_SCSI_TARGET_H__
