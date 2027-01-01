//--------------------------------------------------------------------------------------------------
// File		: scsi_cdrom.h
// Desc		: SCSI CD-ROM ターゲット（PC-FX 用 CD-ROM ドライブ）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SCSI_CDROM_H__
#define	__C62EMU_SCSI_CDROM_H__

#include "common/types.h"
#include "interface/icdmedia.h"
#include "interface/icdaudio.h"
#include "scsi_target.h"

// CD-ROM ドライブの SCSI ID。センスデータの DEVICE ID が 010B 固定（SCSICMD.TXT 5-1）
#define	SCSI_CDROM_ID				(2)

// 読む速さ。ふつうは、待たずに答える（CD エミュレータと同じ）。setSpeed で、本物のドライブのように待たせる
// 1倍速は、1秒に 75 セクター。時間は 1H（15734.26Hz）の 1/1000 を単位にして数える
#define	SCSI_CDROM_H_PER_SEC_E3		(15734264)
#define	SCSI_CDROM_SECTORS_PER_SEC	(75)

// 先読みは、PC-FX の仕様の「CD バッファ 256KB」から、2048 バイトのセクターで 128 
#define	SCSI_CDROM_READ_AHEAD		(128)

// CAUTION: PC-FX のドライブの、頭の移動の時間は、資料がない。同じころの2倍速のドライブの、平均アクセスタイム
//          （1/3 の距離を動く時間）が 250〜350ms なので、1/3 で 300ms になるようにした。離れたセクターの数に比例して、
//          MIN（すぐ隣）から MAX（端から端）まで。MIN と MAX の比は、Mitsumi FX001（1/3 で 280ms、全体で 450ms）に近い形
#define	SCSI_CDROM_SEEK_MIN_MS		(200)
#define	SCSI_CDROM_SEEK_MAX_MS		(500)
#define	SCSI_CDROM_DISC_SECTORS		(333000)	// 端から端（74分）

// CD-DA は 44.1kHz。1H(15734.26Hz) あたり 2.80276 フレーム。端数は 1e-5 単位で積算する 
#define	SCSI_CDROM_DA_FRAMES_PER_H_E5	(280276)

namespace c62emu {
namespace scsi {

class Cdrom : public Target {
public:
	Cdrom(u8 id, ICdMedia *media);
	virtual ~Cdrom();

	// ディスクを入れ替える（nullptr で取り出し）
	void setMedia(ICdMedia *media);

	// CD-DA の出力先（SOUNDBOX のラインイン）。nullptr で無音 
	void setAudioOut(ICdAudioOut *out) { mAudioOut = out; }

	// 読む速さを決める。speed は倍速で、0 なら待たない。seekMin と seekMax は、頭の移動の時間（ミリ秒）
	void setSpeed(u32 speed, u32 seekMin, u32 seekMax);

	// 1H ごとに CD-DA を送り出す 
	virtual void process() override;

	// Target
	virtual void reset() override;

protected:
	virtual void onCommand(const u8 *cdb, u32 len) override;
	virtual void onDataOut(const u8 *buf, u32 len) override;
	virtual u32 refillDataIn(u8 *buf, u32 cap) override;

private:
	void CmdRequestSense(const u8 *cdb);
	void CmdInquiry(const u8 *cdb, bool lunOk);
	void CmdModeSelect(const u8 *cdb);
	void CmdModeSense(const u8 *cdb);
	void CmdReadCapacity();
	void CmdReadToc(const u8 *cdb);
	void CmdNecReadToc(const u8 *cdb);
	void CmdRead(u32 lba, u32 count);
	void CmdSeek(bool isShort, const u8 *cdb);
	void MoveHead(u32 lba);
	u32 WaitSector();
	void CmdReadAddr(u8 type, const u8 *addr, u32 count);
	bool ResolveAddr(u8 type, const u8 *addr, u32 *lba);
	bool Ready();
	// CD-DA 
	enum AudioState {
		AUDIO_STOP = 0,		// 停止、または PLAY END 
		AUDIO_PLAY,
		AUDIO_PAUSE
	};
	void CmdPlayMsf(const u8 *cdb);
	void CmdPlayTrack(const u8 *cdb);
	void CmdPauseResume(const u8 *cdb);
	void CmdAudioSearch(const u8 *cdb);
	void CmdAudioPlay(const u8 *cdb);
	void CmdPlayRelative(u32 track, u32 ofs, u32 count);
	void CmdStartStop(const u8 *cdb);
	void CmdReadSubChannel(const u8 *cdb);
	void CmdReadSubcodeQ(const u8 *cdb);
	void CmdStill();
	bool ResolveAudioAddr(u8 type, const u8 *addr, u32 *lba);
	bool CheckAudioStart(u32 lba);
	void StartAudio(u32 start, u32 end, bool play);
	void StopAudio();

	// 演奏位置（サブコード Q の中身） 
	struct SUBQ {
		u8	control;		// bit2=データ 
		u8	track;			// バイナリ。AAh はリードアウト 
		u8	index;
		u32	abs;			// 論理ブロック 
		u32	rel;			// トラックの先頭からのブロック数 
	};
	void GetSubQ(SUBQ *q);
	bool FindTrack(u32 lba, ICdMedia::TRACK *t);
	void Respond(const u8 *d, u32 len, u32 alloc);
	void Fail(u8 key, u8 sub);
	void ClearSense();

	ICdMedia	*mMedia;		// 破棄しない 
	u8		mSenseKey;
	u8		mSubError;		// SUB ERROR CLASS/CODE（センスデータ Byte09 と Byte12）
	bool	mUnitAttention;
	u8		mUaCode;		// ユニットアテンションの SUB ERROR（0x29=リセット、0x28=ディスク交換）
	u8		mModeFormat;	// ベンダーユニーク MODE SELECT Byte04（XA/SH/EC/EJ）
	u8		mRetry;			// ベンダーユニーク MODE SELECT Byte09（リトライ回数）
	bool	mSelectPf;		// 実行中の MODE SELECT の PF ビット 
	u32		mReadLba;		// 次に読むセクター 

	// 読む速さ。時間の単位は 1H の 1/1000
	u32		mSectorTime;	// 1セクターを読む時間。0 なら、待たない 
	u32		mSeekMin;		// ミリ秒 
	u32		mSeekMax;
	u64		mClock;			// 今の時刻 
	u64		mReadyTime;		// 次のセクターを読み終わる時刻 
	u32		mHeadLba;		// 頭が次に読むセクター 
	u32		mAudioWait;		// 演奏を始めるまでの待ち（H）

	ICdAudioOut	*mAudioOut;		// 破棄しない 
	AudioState	mAudioState;
	u32		mAudioLba;		// 次に読み込むオーディオセクター 
	u32		mAudioEnd;		// 演奏終了 LBA（この手前まで）
	u32		mAudioStart;	// リピート用の演奏開始 LBA 
	u32		mAudioCur;		// いま演奏しているセクター。止まっても覚えている 
	bool	mAudioEnded;	// 終わりまで演奏して止まった 
	bool	mAudioSearched;	// D8h のシークのあとの PAUSE 
	bool	mAudioRepeat;
	bool	mAudioMute;
	u32		mAudioPos;		// セクター内の次のフレーム（C62EMU_CD_DA_FRAMES で次のセクターを読む）
	u32		mAudioAcc;		// 1H あたりのフレーム数の端数 
	s16		mAudioBuf[C62EMU_CD_DA_FRAMES * 2];
};

}	// scsi
}	// c62emu

#endif	// __C62EMU_SCSI_CDROM_H__
