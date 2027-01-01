//--------------------------------------------------------------------------------------------------
// File		: scsi_cdrom.cpp
// Desc		: SCSI CD-ROM ターゲット
//			: 仕様は『GMAKER スタータキットプラス SCSIコマンドの解説』(SCSICMD.TXT)による。
//			: 本物のドライブと、当時の CD エミュレータで違うところは、CD エミュレータに合わせる（NXCD98.TXT 3.3）。
//			: 違いの一覧は、docs/cd-design.md の5章 
//--------------------------------------------------------------------------------------------------
#include "scsi_cdrom.h"
#include <string.h>

// センスキー（SCSICMD.TXT 5-2）
#define	SENSE_NO_SENSE			(0x0)
#define	SENSE_NOT_READY			(0x2)
#define	SENSE_MEDIUM_ERROR		(0x3)
#define	SENSE_ILLEGAL_REQUEST	(0x5)
#define	SENSE_UNIT_ATTENTION	(0x6)

// SUB ERROR CLASS/CODE（SCSICMD.TXT 5-3、scsi_cmd.h）
#define	SUB_NO_SENSE			(0x00)
#define	SUB_NO_DISC				(0x0b)
#define	SUB_NOT_CDROM_DATA		(0x1d)
#define	SUB_INVALID_COMMAND		(0x20)
#define	SUB_INVALID_ADDRESS		(0x21)
#define	SUB_INVALID_PARAMETER	(0x22)
#define	SUB_DISC_CHANGED		(0x28)
#define	SUB_UNIT_RESET			(0x29)
#define	SUB_INVALID_PARAM_LIST	(0x2a)
#define	SUB_UNREADABLE			(0x11)
#define	SUB_NOT_AUDIO_TRACK		(0x1c)
#define	SUB_CMD_SEQUENCE		(0x24)
#define	SUB_NOT_PLAY_STATE		(0x2c)

// 初期のベンダーユニークモード。XA=0、SH=0、EC=0、EJ=00、リトライ 15 回（SCSICMD.TXT 第4章）
// CAUTION: DISC ID が XA のときの初期値（XA=1、SH=1、EJ=01）は、ディスク情報を持たないので使っていない 
#define	MODE_FORMAT_DEFAULT		(0x00)
#define	MODE_RETRY_DEFAULT		(0x0f)

#define	CD_PREGAP				(150)		// 論理ブロック 0 は 0分2秒0フレーム 

namespace c62emu {
namespace scsi {

static u8 ToBcd(u32 v)
{
	return ((u8)(((v / 10) << 4) | (v % 10)));
}
static u32 FromBcd(u8 v)
{
	return ((u32)((v >> 4) * 10 + (v & 0xf)));
}
static void LbaToMsf(u32 lba, u32 *m, u32 *s, u32 *f)
{
	u32 a = lba + CD_PREGAP;
	*m = a / (60 * 75);
	*s = (a / 75) % 60;
	*f = a % 75;
}
static u32 BE32(const u8 *p)
{
	return (((u32)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]);
}

// サブチャンネルのアドレス。MSF なら 0,分,秒,フレーム（バイナリ）。ofs は、0分0秒から論理ブロック 0 までの数 
static void PutAddr(u8 *p, u32 v, bool msf, u32 ofs)
{
	if (msf) {
		v += ofs;
		v = ((v / (60 * 75)) << 16) | (((v / 75) % 60) << 8) | (v % 75);
	}
	p[0] = (u8)(v >> 24);
	p[1] = (u8)(v >> 16);
	p[2] = (u8)(v >> 8);
	p[3] = (u8)v;
}

//--------------------------------------------------------------------------------------------------
// Cdrom
// Desc		: コンストラクタ 
// Param	: SCSI ID 
//			: メディア（nullptr で未挿入）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Cdrom::Cdrom(u8 id, ICdMedia *media)
	: Target(id)
{
	mMedia = media;
	mAudioOut = nullptr;
	mSectorTime = 0;
	mSeekMin = SCSI_CDROM_SEEK_MIN_MS;
	mSeekMax = SCSI_CDROM_SEEK_MAX_MS;
	mClock = 0;
	mReadyTime = 0;
	mHeadLba = 0;
	Cdrom::reset();
}
//--------------------------------------------------------------------------------------------------
// ~Cdrom
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Cdrom::~Cdrom()
{
}
//--------------------------------------------------------------------------------------------------
// setMedia
// Desc		: ディスクを入れ替える 
// Param	: メディア 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::setMedia(ICdMedia *media)
{
	mMedia = media;
	mUnitAttention = true;
	mUaCode = SUB_DISC_CHANGED;
	mAudioCur = 0;
	StopAudio();
}
//--------------------------------------------------------------------------------------------------
// setSpeed
// Desc		: 読む速さを決める 
// Param	: 倍速。0 なら、待たずに答える（CD エミュレータと同じ）
//			: 頭を、すぐ近くに動かす時間（ミリ秒）
//			: 端から端まで動かす時間（ミリ秒）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::setSpeed(u32 speed, u32 seekMin, u32 seekMax)
{
	mSectorTime = (speed > 0) ? (SCSI_CDROM_H_PER_SEC_E3 / (SCSI_CDROM_SECTORS_PER_SEC * speed)) : 0;
	mSeekMin = seekMin;
	mSeekMax = (seekMax > seekMin) ? seekMax : seekMin;
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット（電源投入、バスリセット、BUS DEVICE RESET）
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::reset()
{
	Target::reset();
	ClearSense();
	mUnitAttention = true;
	mUaCode = SUB_UNIT_RESET;
	mModeFormat = MODE_FORMAT_DEFAULT;		// MODE SELECT の値は初期値に戻る 
	mRetry = MODE_RETRY_DEFAULT;
	mSelectPf = false;
	mReadLba = 0;
	mAudioCur = 0;
	StopAudio();
}
//--------------------------------------------------------------------------------------------------
// onCommand
// Desc		: コマンド処理 
// Param	: CDB 
//			: CDB の長さ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::onCommand(const u8 *cdb, u32 /*len*/)
{
	// CAUTION	: READ HEADER(44) は未実装 
	
	u8 op = cdb[0];
	bool lunOk = ((cdb[1] >> 5) == 0);

	// NO OPERATION と REQUEST SENSE 以外のコマンドを実行すると、センスデータは消える。
	// 本物のドライブは REQUEST SENSE でも消えるが、CD エミュレータでは消えない 
	if ((op != 0x03) && (op != 0x0d)) {
		ClearSense();
	}

	// INQUIRY と REQUEST SENSE 以外は、ユニットアテンションが先に返る 
	if (mUnitAttention && (op != 0x03) && (op != 0x12)) {
		mUnitAttention = false;
		Fail(SENSE_UNIT_ATTENTION, mUaCode);
		return;
	}

	// LUN は 000 だけ 
	if (!lunOk && (op != 0x03) && (op != 0x12)) {
		Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_PARAMETER);
		return;
	}

	switch (op) {
	case 0x00:	// TEST UNIT READY
		if (Ready()) {
			finish(SCSI_STATUS_GOOD);
		}
		break;

	case 0x03:	// REQUEST SENSE
		CmdRequestSense(cdb);
		break;

	case 0x08: {	// READ(6)。0 ブロックは 256 ブロック 
		if (!Ready()) {
			break;
		}
		u32 lba = ((cdb[1] & 0x1f) << 16) | (cdb[2] << 8) | cdb[3];
		u32 count = cdb[4] ? cdb[4] : 256;
		CmdRead(lba, count);
		break;
	}

	case 0x12:	// INQUIRY
		CmdInquiry(cdb, lunOk);
		break;

	case 0x15:	// MODE SELECT
		CmdModeSelect(cdb);
		break;

	case 0x1a:	// MODE SENSE
		CmdModeSense(cdb);
		break;

	case 0x25:	// READ CD-ROM CAPACITY
		CmdReadCapacity();
		break;

	case 0x28:	// READ EXTENDED(10)。0 ブロックは何も転送せず正常終了 
		if (Ready()) {
			CmdReadAddr(cdb[9] >> 6, &cdb[2], (cdb[7] << 8) | cdb[8]);
		}
		break;

	case 0xa8:	// READ(12)
		if (Ready()) {
			CmdReadAddr(cdb[11] >> 6, &cdb[2], BE32(&cdb[6]));
		}
		break;

	case 0x47:	// PLAY AUDIO MSF
		CmdPlayMsf(cdb);
		break;

	case 0x48:	// PLAY AUDIO TRACK INDEX
		CmdPlayTrack(cdb);
		break;

	case 0x49:	// PLAY AUDIO TRACK RELATIVE
		CmdPlayRelative(cdb[6], BE32(&cdb[2]), (cdb[7] << 8) | cdb[8]);
		break;

	case 0xa9:	// PLAY AUDIO TRACK RELATIVE(12)
		CmdPlayRelative(cdb[10], BE32(&cdb[2]), BE32(&cdb[6]));
		break;

	case 0x42:	// READ SUB-CHANNEL
		CmdReadSubChannel(cdb);
		break;

	case 0xdd:	// READ SUBCODE-Q
		CmdReadSubcodeQ(cdb);
		break;

	case 0x1b:	// START/STOP UNIT
		CmdStartStop(cdb);
		break;

	case 0x4b:	// PAUSE/RESUME
		CmdPauseResume(cdb);
		break;

	case 0xd8:	// AUDIO TRACK SEARCH
		CmdAudioSearch(cdb);
		break;

	case 0xd9:	// PLAY
		CmdAudioPlay(cdb);
		break;

	case 0xda:	// STILL
		CmdStill();
		break;

	case 0x43:	// READ TOC
		CmdReadToc(cdb);
		break;

	case 0xde:	// NEC READ TOC
		CmdNecReadToc(cdb);
		break;

	case 0x0b:	// SEEK(6)
	case 0x2b:	// SEEK EXTENDED(10)
		CmdSeek(op == 0x0b, cdb);
		break;

	// 何もしないで正常終了するもの 
	case 0x01:	// REZERO UNIT
	case 0x0d:	// NO OPERATION
	case 0x16:	// RESERVE
	case 0x17:	// RELEASE
	case 0x1d:	// SEND DIAGNOSTIC
	case 0x2f:	// VERIFY
	case 0xaf:	// VERIFY(12)
	case 0xd2:	// AUDIO SCAN。PC-FX では何もせず GOOD（資料 1-30）
	case 0xdb:	// SET STOP-TIME。PC-FX では無効で GOOD（資料 1-34）
		finish(SCSI_STATUS_GOOD);
		break;

	// CD エミュレータは、イジェクト機能がないドライブとして振る舞い、CHECK CONDITION を返す。
	// CAUTION: センスデータの中身は資料にない。知らないコマンドと同じにしている 
	case 0x1e:	// PREVENT/ALLOW MEDIUM REMOVAL
	case 0xdc:	// EJECT
		Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_COMMAND);
		break;

	// PLAY AUDIO(10)(45h/A5h) は資料のコマンド一覧にない 

	default:
		Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_COMMAND);
		break;
	}
}
//--------------------------------------------------------------------------------------------------
// onDataOut
// Desc		: データアウトを受け取った（MODE SELECT のパラメータ）
// Param	: データ 
//			: バイト数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::onDataOut(const u8 *buf, u32 len)
{
	// ヘッダ 4 バイト。ブロックディスクリプタ長はベンダーユニークのとき 0 
	if (len < 4) {
		return;
	}

	if (!mSelectPf) {

		// ベンダーユニーク（SCSICMD.TXT 第4章）
		if ((buf[3] == 0) && (len >= 10)) {
			mModeFormat = buf[4];
			mRetry = buf[9] & 0x0f;
		}
	}

	// CAUTION: PF=1（SCSI-2 のページ 29h/2Ah/2Bh/0Eh）は、値を保持しない 
}
//--------------------------------------------------------------------------------------------------
// refillDataIn
// Desc		: READ のデータを補充する（1ブロック）
// Param	: バッファ 
//			: 最大バイト数 
// Return	: 書いたバイト数。0 は失敗 
//--------------------------------------------------------------------------------------------------
u32 Cdrom::refillDataIn(u8 *buf, u32 cap)
{
	// CAUTION	: 転送サイズは MODE SELECT の EJ/XA に依らず 2048 バイトだけ。
	//			  2336/2340/2056 には ICdMedia に生セクターの読み出しが要る 
	
	if (cap < C62EMU_CD_USER_SIZE) {
		return (0);
	}
	if (!mMedia || !mMedia->readSector(mReadLba, buf)) {
		Fail(SENSE_MEDIUM_ERROR, SUB_UNREADABLE);
		return (0);
	}
	mReadLba++;
	setDelay(WaitSector());
	return (C62EMU_CD_USER_SIZE);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// CmdRequestSense
// Desc		: REQUEST SENSE 
// Param	: CDB 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdRequestSense(const u8 *cdb)
{
	u8 d[18];
	memset(d, 0, sizeof(d));
	d[0] = 0x70;						// ERROR CODE。VALID=0（INFORMATION BYTE は使わない）
	d[2] = mSenseKey;
	d[7] = 0x0a;						// ADDITIONAL SENSE LENGTH は常に 0Ah 
	d[8] = (u8)(SCSI_CDROM_ID << 3);	// DEVICE ID（010B 固定）
	d[9] = mSubError;
	d[12] = mSubError;					// Byte09 と同じ。Byte12 を参照すること 

	// 長さ 0 は先頭 4 バイト、18 バイト以上は 18 バイト 
	u32 alloc = cdb[4] ? cdb[4] : 4;
	Respond(d, sizeof(d), alloc);
	mUnitAttention = false;
}
//--------------------------------------------------------------------------------------------------
// CmdInquiry
// Desc		: INQUIRY（SCSICMD.TXT 1-8）
// Param	: CDB 
//			: LUN が 0 か 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdInquiry(const u8 *cdb, bool lunOk)
{
	u8 d[36];
	memset(d, 0, sizeof(d));

	if (!lunOk) {

		// LUN が 0 以外は 7Fh。以降は不定 
		d[0] = 0x7f;
	}
	else {
		d[0] = 0x05;
		d[1] = 0x80;
		d[2] = 0x02;
		d[3] = 0x00;
		d[4] = 0x1f;
		memcpy(&d[8],  "NEC     ", 8);
		memcpy(&d[16], "CD-ROM DRIVE:FX ", 16);
		memcpy(&d[32], "1.0E", 4);		// PC-FX ボード/PC-FXGA は末尾に E が付く 
	}

	// 指定が 36 バイト以上でも 36 バイトだけ 
	Respond(d, sizeof(d), cdb[4]);
}
//--------------------------------------------------------------------------------------------------
// CmdModeSelect
// Desc		: MODE SELECT 
// Param	: CDB 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdModeSelect(const u8 *cdb)
{
	mSelectPf = (cdb[1] & 0x10) != 0;

	// パラメータ・リスト長が 0 のときは初期設定値になる 
	if (cdb[4] == 0) {
		mModeFormat = MODE_FORMAT_DEFAULT;
		mRetry = MODE_RETRY_DEFAULT;
		finish(SCSI_STATUS_GOOD);
		return;
	}
	startDataOut(cdb[4]);
}
//--------------------------------------------------------------------------------------------------
// CmdModeSense
// Desc		: MODE SENSE（SCSICMD.TXT 1-12、第3章、第4章）
// Param	: CDB 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdModeSense(const u8 *cdb)
{
	bool dbd = (cdb[1] & 0x08) != 0;
	u8 pc = cdb[2] >> 6;
	u8 page = cdb[2] & 0x3f;
	u8 d[64];
	u32 n = 0;
	memset(d, 0, sizeof(d));

	// DBD、PC、ページコードがすべて 0 のときはベンダーユニーク 
	if (!dbd && (pc == 0) && (page == 0)) {
		d[0] = 0x09;
		d[4] = mModeFormat;
		d[9] = mRetry;
		Respond(d, 10, cdb[4]);
		return;
	}

	// SCSI-2。ヘッダ（ブロックディスクリプタ長は DBD で 08h か 00h）
	n = 4;
	if (!dbd) {
		d[3] = 0x08;
		u32 blocks = (mMedia && mMedia->isLoaded()) ? mMedia->sectorCount() : 0;
		d[5] = (u8)(blocks >> 16);
		d[6] = (u8)(blocks >> 8);
		d[7] = (u8)blocks;
		d[9] = 0x00;
		d[10] = 0x08;		// 2048 バイト 
		d[11] = 0x00;
		n += 8;
	}

	// ページ。CAUTION: 値は固定（初期値）。MODE SELECT で変えても反映しない 
	switch (page) {
	case 0x29:	// バッファ利用（先読み用リングバッファ 256K）
		d[n++] = 0x29;
		d[n++] = 0x01;
		d[n++] = 0x00;
		break;

	case 0x2a:	// エラーカウント 
		d[n++] = 0x2a;
		d[n++] = 0x02;
		d[n++] = 0x00;
		d[n++] = 0x00;
		break;

	case 0x2b:	// ピッチコントロール 
		d[n++] = 0x2b;
		d[n++] = 0x01;
		d[n++] = 0x00;
		break;

	case 0x0e:	// オーディオコントロール（IMMED=1、ステレオ）
		d[n++] = 0x0e;
		d[n++] = 0x0e;
		d[n++] = 0x04;
		n += 5;
		d[n++] = 0x01;		// Port0 Control（L）
		d[n++] = 0xff;
		d[n++] = 0x02;		// Port1 Control（R）
		d[n++] = 0xff;
		n += 4;
		break;

	default:
		Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_PARAMETER);
		return;
	}

	d[0] = (u8)(n - 1);		// 自分を含まない全データバイト数 
	Respond(d, n, cdb[4]);
}
//--------------------------------------------------------------------------------------------------
// CmdReadCapacity
// Desc		: READ CD-ROM CAPACITY 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdReadCapacity()
{
	if (!Ready()) {
		return;
	}
	u32 last = mMedia->sectorCount() - 1;
	u32 bs = C62EMU_CD_USER_SIZE;	// CAUTION: 最新の MODE SELECT のブロック長ではなく 2048 固定 
	u8 d[8] = {
		(u8)(last >> 24), (u8)(last >> 16), (u8)(last >> 8), (u8)last,
		(u8)(bs >> 24), (u8)(bs >> 16), (u8)(bs >> 8), (u8)bs
	};
	respondData(d, sizeof(d));
}
//--------------------------------------------------------------------------------------------------
// CmdReadToc
// Desc		: READ TOC（43h。SCSICMD.TXT 1-21）
// Param	: CDB 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdReadToc(const u8 *cdb)
{
	if (!Ready()) {
		return;
	}

	bool msf = (cdb[1] & 0x02) != 0;
	u32 start = cdb[6];
	u32 alloc = (cdb[7] << 8) | cdb[8];
	u32 tracks = mMedia->trackCount();

	// 先頭トラック番号はバイナリ。AAh はリードアウト。
	// 最後のトラックより大きい番号は、本物のドライブではエラー。CD エミュレータはリードアウトを返す 
	u32 first = 1;
	u32 last = tracks;
	if (start == 0) {
		start = first;
	}
	if (start > last) {
		start = 0xaa;
	}

	u8 d[4 + 8 * 100];
	u32 n = 4;
	for (u32 t = (start == 0xaa) ? (last + 1) : start; t <= last + 1; t++) {
		u32 lba;
		u8 control = 0;
		u8 no = (u8)t;
		if (t > last) {
			lba = mMedia->sectorCount();
			no = 0xaa;
		}
		else {
			ICdMedia::TRACK ti;
			if (!mMedia->trackInfo(t - 1, &ti)) {
				Fail(SENSE_MEDIUM_ERROR, SUB_UNREADABLE);
				return;
			}
			lba = ti.startLba;
			control = ti.isData ? 0x04 : 0x00;
		}
		d[n + 0] = 0;
		d[n + 1] = (u8)((1 << 4) | control);	// ADR=1、CONTROL 
		d[n + 2] = no;
		d[n + 3] = 0;
		if (msf) {
			u32 m, s, f;
			LbaToMsf(lba, &m, &s, &f);
			d[n + 4] = 0;
			d[n + 5] = (u8)m;
			d[n + 6] = (u8)s;
			d[n + 7] = (u8)f;
		}
		else {
			d[n + 4] = (u8)(lba >> 24);
			d[n + 5] = (u8)(lba >> 16);
			d[n + 6] = (u8)(lba >> 8);
			d[n + 7] = (u8)lba;
		}
		n += 8;
	}
	d[0] = (u8)((n - 2) >> 8);
	d[1] = (u8)(n - 2);
	d[2] = (u8)first;
	d[3] = (u8)last;
	Respond(d, n, alloc);
}
//--------------------------------------------------------------------------------------------------
// CmdNecReadToc
// Desc		: NEC READ TOC（DEh。SCSICMD.TXT 1-37）
// Param	: CDB 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdNecReadToc(const u8 *cdb)
{
	// CAUTION	: TYPE=3（リードインの生TOC）は未実装。TYPE=0 の曲番号と TYPE=1 のアドレスは BCD で返す
	//			  （資料は TYPE=0 の表現を明記していない）

	if (!Ready()) {
		return;
	}

	u32 type = cdb[1] & 0x03;
	u32 tracks = mMedia->trackCount();
	u8 d[4];
	memset(d, 0, sizeof(d));

	switch (type) {
	case 0:		// 最小曲番、最大曲番 
		d[0] = ToBcd(1);
		d[1] = ToBcd(tracks);
		break;

	case 1: {	// リードアウトの開始アドレス（絶対時間）。本物のドライブは + 1 を返す 
		u32 m, s, f;
		LbaToMsf(mMedia->sectorCount(), &m, &s, &f);
		d[0] = ToBcd(m);
		d[1] = ToBcd(s);
		d[2] = ToBcd(f);
		break;
	}

	case 2: {	// 指定曲の開始アドレスとコントロール。TNO は BCD 
		u32 tno = FromBcd(cdb[2]);
		ICdMedia::TRACK ti;
		if ((tno < 1) || (tno > tracks) || !mMedia->trackInfo(tno - 1, &ti)) {
			Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_PARAMETER);
			return;
		}
		u32 m, s, f;
		LbaToMsf(ti.startLba, &m, &s, &f);
		d[0] = ToBcd(m);
		d[1] = ToBcd(s);
		d[2] = ToBcd(f);
		d[3] = ti.isData ? 0x04 : 0x00;
		break;
	}

	default:
		Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_PARAMETER);
		return;
	}

	// 転送は 4 バイト 
	respondData(d, sizeof(d));
}
//--------------------------------------------------------------------------------------------------
// CmdReadAddr
// Desc		: READ EXTENDED(10)/READ(12)。アドレスは TYPE で変わる 
// Param	: TYPE（0=論理ブロック、1=MSF の BCD、2=TNO の BCD）
//			: アドレス 4 バイト 
//			: ブロック数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdReadAddr(u8 type, const u8 *addr, u32 count)
{
	u32 lba;
	if (!ResolveAddr(type, addr, &lba)) {
		Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_PARAMETER);
		return;
	}
	CmdRead(lba, count);
}
//--------------------------------------------------------------------------------------------------
// ResolveAddr
// Desc		: アドレス指定を論理ブロックにする 
// Param	: TYPE 
//			: アドレス 4 バイト 
//			: 論理ブロック（出力）
// Return	: true=成功 
//--------------------------------------------------------------------------------------------------
bool Cdrom::ResolveAddr(u8 type, const u8 *addr, u32 *lba)
{
	switch (type) {
	case 0:
		*lba = BE32(addr);
		return (true);

	case 1: {	// 分, 秒, フレーム, 0（BCD）
		u32 a = (FromBcd(addr[0]) * 60 + FromBcd(addr[1])) * 75 + FromBcd(addr[2]);
		if (a < CD_PREGAP) {
			return (false);
		}
		*lba = a - CD_PREGAP;
		return (true);
	}

	case 2: {	// TNO, 0, 0, 0（BCD）
		ICdMedia::TRACK ti;
		u32 tno = FromBcd(addr[0]);
		if (!mMedia || (tno < 1) || !mMedia->trackInfo(tno - 1, &ti)) {
			return (false);
		}
		*lba = ti.startLba;
		return (true);
	}

	default:
		break;
	}
	return (false);
}
//--------------------------------------------------------------------------------------------------
// CmdRead
// Desc		: READ の共通処理 
// Param	: 先頭 LBA 
//			: セクター数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdRead(u32 lba, u32 count)
{
	if (count == 0) {
		finish(SCSI_STATUS_GOOD);	// 何も転送しないで正常終了 
		return;
	}
	if (((u64)lba + count) > mMedia->sectorCount()) {
		Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_ADDRESS);
		return;
	}

	// オーディオトラックは読めない 
	ICdMedia::TRACK ti;
	if (FindTrack(lba, &ti) && !ti.isData) {
		Fail(SENSE_MEDIUM_ERROR, SUB_NOT_CDROM_DATA);
		return;
	}
	StopAudio();
	mReadLba = lba;
	MoveHead(lba);
	startDataIn(count * C62EMU_CD_USER_SIZE);
}
//--------------------------------------------------------------------------------------------------
// CmdSeek
// Desc		: SEEK（0Bh、2Bh）。頭を動かし始める。次に、そこから読むときは、残りの時間だけ待つ 
// Param	: 6 バイトの命令なら true 
//			: CDB 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdSeek(bool isShort, const u8 *cdb)
{
	// CAUTION	: 動き終わるのを待たずに、GOOD を返す。資料では、待つかどうかを確認できていない 

	u32 lba = ((cdb[1] & 0x1f) << 16) | (cdb[2] << 8) | cdb[3];
	if (mMedia && (isShort || ResolveAddr(cdb[9] >> 6, &cdb[2], &lba)) && (lba < mMedia->sectorCount())) {
		MoveHead(lba);
	}
	finish(SCSI_STATUS_GOOD);
}
//--------------------------------------------------------------------------------------------------
// MoveHead
// Desc		: 頭を動かす。続きのセクターなら、そのまま読み続けているので、動かない 
// Param	: 次に読むセクター 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::MoveHead(u32 lba)
{
	if ((mSectorTime == 0) || (lba == mHeadLba)) {
		mHeadLba = lba;
		return;
	}
	u32 distance = (lba > mHeadLba) ? (lba - mHeadLba) : (mHeadLba - lba);
	if (distance > SCSI_CDROM_DISC_SECTORS) {
		distance = SCSI_CDROM_DISC_SECTORS;
	}
	u32 ms = mSeekMin + (u32)((u64)(mSeekMax - mSeekMin) * distance / SCSI_CDROM_DISC_SECTORS);
	mReadyTime = mClock + (u64)ms * SCSI_CDROM_H_PER_SEC_E3 / 1000 + mSectorTime;
	mHeadLba = lba;
}
//--------------------------------------------------------------------------------------------------
// WaitSector
// Desc		: 頭の位置のセクターを読み終わるまでの時間を調べて、頭を1つ進める 
// Param	: なし 
// Return	: 待つ時間（H）
//--------------------------------------------------------------------------------------------------
u32 Cdrom::WaitSector()
{
	mHeadLba++;
	if (mSectorTime == 0) {
		return (0);
	}

	// 頼まれない間も、少し先まで読んでいる 
	u64 ahead = (u64)mSectorTime * SCSI_CDROM_READ_AHEAD;
	if (mReadyTime + ahead < mClock) {
		mReadyTime = mClock - ahead;
	}
	u64 wait = (mReadyTime > mClock) ? (mReadyTime - mClock) : 0;
	mReadyTime += mSectorTime;
	return ((u32)((wait + 999) / 1000));
}
//--------------------------------------------------------------------------------------------------
// Ready
// Desc		: ディスクが読める状態か。だめなら CHECK CONDITION にする 
// Param	: なし 
// Return	: true=READY 
//--------------------------------------------------------------------------------------------------
bool Cdrom::Ready()
{
	if (!mMedia || !mMedia->isLoaded()) {
		Fail(SENSE_NOT_READY, SUB_NO_DISC);
		return (false);
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// FindTrack
// Desc		: LBA を含むトラックを探す 
// Param	: LBA 
//			: トラック情報（出力）
// Return	: true=見つかった 
//--------------------------------------------------------------------------------------------------
bool Cdrom::FindTrack(u32 lba, ICdMedia::TRACK *t)
{
	u32 n = mMedia->trackCount();
	for (u32 i = 0; i < n; i++) {
		if (mMedia->trackInfo(i, t) && (lba >= t->startLba) && (lba < t->startLba + t->length)) {
			return (true);
		}
	}
	return (false);
}
//--------------------------------------------------------------------------------------------------
// Respond
// Desc		: 応答を、確保長 alloc に切り詰めて返す 
// Param	: データ 
//			: データの長さ 
//			: イニシエータが受け取りたいバイト数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::Respond(const u8 *d, u32 len, u32 alloc)
{
	respondData(d, (alloc < len) ? alloc : len);
}
//--------------------------------------------------------------------------------------------------
// Fail
// Desc		: CHECK CONDITION で終わる 
// Param	: センスキー 
//			: SUB ERROR CLASS/CODE 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::Fail(u8 key, u8 sub)
{
	mSenseKey = key;
	mSubError = sub;
	finish(SCSI_STATUS_CHECK_CONDITION);
}
//--------------------------------------------------------------------------------------------------
// ClearSense
// Desc		: センスデータを消す 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::ClearSense()
{
	mSenseKey = SENSE_NO_SENSE;
	mSubError = SUB_NO_SENSE;
}

//--------------------------------------------------------------------------------------------------
// process
// Desc		: 1H ごとの処理。再生中なら CD-DA を 1H 分（約 2.8 フレーム）送り出す 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::process()
{
	Target::process();
	mClock += 1000;

	if (mAudioState != AUDIO_PLAY) {
		return;
	}
	if (mAudioWait > 0) {
		mAudioWait--;			// 頭を動かしている 
		return;
	}

	mAudioAcc += SCSI_CDROM_DA_FRAMES_PER_H_E5;
	u32 n = mAudioAcc / 100000;
	mAudioAcc %= 100000;

	s16 out[8 * 2];
	u32 done = 0;
	while ((done < n) && (done < 8)) {

		// 次のセクターが要る 
		if (mAudioPos >= C62EMU_CD_DA_FRAMES) {
			if (mAudioLba >= mAudioEnd) {
				if (!mAudioRepeat) {
					mAudioState = AUDIO_STOP;		// PLAY END 
					mAudioEnded = true;
					break;
				}
				mAudioLba = mAudioStart;
			}

			// データのセクターは、そのまま音になる。読めないセクターは無音 
			if (!mMedia || !mMedia->readAudio(mAudioLba, mAudioBuf)) {
				memset(mAudioBuf, 0, sizeof(mAudioBuf));
			}
			mAudioCur = mAudioLba;
			mAudioLba++;
			mHeadLba = mAudioLba;
			mAudioPos = 0;
		}

		// CAUTION: PLAY MODE はステレオ固定（PC-FX は常にステレオ。資料 1-32）
		if (mAudioMute) {
			out[done * 2 + 0] = 0;
			out[done * 2 + 1] = 0;
		}
		else {
			out[done * 2 + 0] = mAudioBuf[mAudioPos * 2 + 0];
			out[done * 2 + 1] = mAudioBuf[mAudioPos * 2 + 1];
		}
		mAudioPos++;
		done++;
	}
	if (mAudioOut && (done > 0)) {
		mAudioOut->writeCdAudio(out, done);
	}
}
//--------------------------------------------------------------------------------------------------
// CmdPlayMsf
// Desc		: PLAY AUDIO MSF（47h。開始、終了とも MSF のバイナリ。終了の手前まで）
// Param	: CDB 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdPlayMsf(const u8 *cdb)
{
	if (!Ready()) {
		return;
	}
	u32 s = (cdb[3] * 60 + cdb[4]) * 75 + cdb[5];
	u32 e = (cdb[6] * 60 + cdb[7]) * 75 + cdb[8];
	if ((s < CD_PREGAP) || (e < CD_PREGAP)) {
		Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_ADDRESS);
		return;
	}
	s -= CD_PREGAP;
	e -= CD_PREGAP;
	if ((s > e) || (e > mMedia->sectorCount())) {
		Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_ADDRESS);
		return;
	}
	if (s == e) {
		finish(SCSI_STATUS_GOOD);	// 何も演奏しない 
		return;
	}
	StartAudio(s, e, true);
	finish(SCSI_STATUS_GOOD);
}
//--------------------------------------------------------------------------------------------------
// CmdPlayTrack
// Desc		: PLAY AUDIO TRACK INDEX（48h。開始トラックの頭から、終了トラックの頭の手前まで）
// Param	: CDB 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdPlayTrack(const u8 *cdb)
{
	// CAUTION	: インデックス番号は無視する（PC-FX、資料 1-24）
	
	if (!Ready()) {
		return;
	}
	u32 tracks = mMedia->trackCount();
	u32 st = cdb[4];
	u32 et = cdb[7];
	if ((st < 1) || (st > tracks) || (et < st)) {
		Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_PARAMETER);
		return;
	}
	ICdMedia::TRACK ti;
	u32 s, e;
	mMedia->trackInfo(st - 1, &ti);
	s = ti.startLba;
	if ((et > tracks) || !mMedia->trackInfo(et - 1, &ti)) {
		e = mMedia->sectorCount();		// リードアウト 
	}
	else {
		e = ti.startLba;
	}
	if (e <= s) {
		e = s;
	}
	if (s == e) {
		finish(SCSI_STATUS_GOOD);
		return;
	}
	StartAudio(s, e, true);
	finish(SCSI_STATUS_GOOD);
}
//--------------------------------------------------------------------------------------------------
// CmdPauseResume
// Desc		: PAUSE/RESUME（4Bh）
// Param	: CDB 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdPauseResume(const u8 *cdb)
{
	bool resume = (cdb[8] & 1) != 0;
	if (mAudioState == AUDIO_STOP) {

		// PLAY END のあと、または演奏していない 
		Fail(SENSE_ILLEGAL_REQUEST, SUB_NOT_PLAY_STATE);
		return;
	}
	if (resume) {
		mAudioState = AUDIO_PLAY;
	}
	else {
		mAudioState = AUDIO_PAUSE;
		mAudioSearched = false;
	}
	finish(SCSI_STATUS_GOOD);
}
//--------------------------------------------------------------------------------------------------
// CmdAudioSearch
// Desc		: AUDIO TRACK SEARCH（D8h）。シークして PAUSE、または PLAY（リードアウトまで）
// Param	: CDB 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdAudioSearch(const u8 *cdb)
{
	if (!Ready()) {
		return;
	}
	u32 lba;
	if (!ResolveAudioAddr(cdb[9] >> 6, &cdb[2], &lba) || (lba >= mMedia->sectorCount())) {
		Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_ADDRESS);
		return;
	}
	if (!CheckAudioStart(lba)) {
		return;
	}
	bool play = (cdb[1] & 1) != 0;
	StartAudio(lba, mMedia->sectorCount(), play);
	mAudioSearched = !play;
	mAudioMute = false;
	finish(SCSI_STATUS_GOOD);
}
//--------------------------------------------------------------------------------------------------
// CmdAudioPlay
// Desc		: PLAY（D9h）。D8h(PLAY=0) でシークした位置から、終了アドレスまで演奏する 
// Param	: CDB 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdAudioPlay(const u8 *cdb)
{
	// CAUTION	: PLAY MODE は 000B(MUTE)、100B(リピート)だけ区別する。BUSY 演奏(101B)は通常の演奏 
	
	if (!Ready()) {
		return;
	}
	if (mAudioState != AUDIO_PAUSE) {
		Fail(SENSE_ILLEGAL_REQUEST, SUB_CMD_SEQUENCE);
		return;
	}
	u8 mode = cdb[1] & 0x07;
	u32 lba;
	if ((mode == 7) || !ResolveAudioAddr(cdb[9] >> 6, &cdb[2], &lba) || (lba > mMedia->sectorCount())) {
		Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_PARAMETER);
		return;
	}
	if (lba <= mAudioLba) {
		finish(SCSI_STATUS_GOOD);		// 何も演奏しない 
		mAudioState = AUDIO_STOP;
		return;
	}
	mAudioEnd = lba;
	mAudioMute = (mode == 0);
	mAudioRepeat = (mode == 4);
	mAudioState = AUDIO_PLAY;
	finish(SCSI_STATUS_GOOD);
}
//--------------------------------------------------------------------------------------------------
// CmdStill
// Desc		: STILL（DAh）。演奏中の一時停止 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdStill()
{
	if (mAudioState == AUDIO_STOP) {
		Fail(SENSE_ILLEGAL_REQUEST, SUB_NOT_PLAY_STATE);
		return;
	}
	mAudioState = AUDIO_PAUSE;
	mAudioSearched = false;
	finish(SCSI_STATUS_GOOD);
}
//--------------------------------------------------------------------------------------------------
// CmdPlayRelative
// Desc		: PLAY AUDIO TRACK RELATIVE（49h、A9h）。トラックの先頭から数えた位置を演奏する 
//			: CAUTION: SCSICMD.TXT では、49h は PC-FXGA では使えない。CD エミュレータの資料には、どちらも 
//			: 演奏すると書いてあるので、CD エミュレータに合わせた 
// Param	: 開始トラック 
//			: トラックの先頭からのブロック数 
//			: 演奏するブロック数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdPlayRelative(u32 track, u32 ofs, u32 count)
{
	if (!Ready()) {
		return;
	}
	ICdMedia::TRACK ti;
	if ((track < 1) || !mMedia->trackInfo(track - 1, &ti)) {
		Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_PARAMETER);
		return;
	}
	u64 s = (u64)ti.startLba + ofs;
	u64 e = s + count;
	if (e > mMedia->sectorCount()) {
		Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_ADDRESS);
		return;
	}
	if (count > 0) {
		StartAudio((u32)s, (u32)e, true);
	}
	finish(SCSI_STATUS_GOOD);
}
//--------------------------------------------------------------------------------------------------
// CmdStartStop
// Desc		: START/STOP UNIT（1Bh。SCSICMD.TXT 1-13）。START=0 で演奏を止める 
//			: 本物のドライブは、止まっているときの停止をエラーにするが、CD エミュレータは GOOD を返す 
// Param	: CDB 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdStartStop(const u8 *cdb)
{
	bool start = (cdb[4] & 0x01) != 0;
	bool loej = (cdb[4] & 0x02) != 0;

	// STOP&EJECT。イジェクト機能がないので、EJECT(DCh) と同じにしている 
	if (loej && !start) {
		Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_COMMAND);
		return;
	}
	if (!start) {
		StopAudio();
	}
	finish(SCSI_STATUS_GOOD);
}
//--------------------------------------------------------------------------------------------------
// CmdReadSubChannel
// Desc		: READ SUB-CHANNEL（42h。SCSICMD.TXT 1-20、第2章） 
//			: CAUTION: 資料の表では、4 バイト目がどのフォーマットでも 00h になっている。誤記とみて、指定された番号を返す 
//			: CAUTION: 13h（演奏終了）は、次に演奏するか止めるまで返し続ける。1度だけ返すのかは、資料にない 
// Param	: CDB 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdReadSubChannel(const u8 *cdb)
{
	if (!Ready()) {
		return;
	}
	bool msf = (cdb[1] & 0x02) != 0;
	bool subq = (cdb[2] & 0x40) != 0;
	u8 format = cdb[3];
	u32 alloc = (cdb[7] << 8) | cdb[8];
	u8 d[48];
	u32 n = 4;
	memset(d, 0, sizeof(d));

	// ヘッダ 
	switch (mAudioState) {
	case AUDIO_PLAY:	d[1] = 0x11; break;
	case AUDIO_PAUSE:	d[1] = 0x12; break;
	default:			d[1] = mAudioEnded ? 0x13 : 0x15; break;
	}

	if (subq) {
		if (format > 3) {
			Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_PARAMETER);
			return;
		}
		d[4] = format;

		// 現在位置 
		if (format <= 1) {
			SUBQ q;
			GetSubQ(&q);
			d[5] = (1 << 4) | q.control;		// ADR=1、CONTROL 
			d[6] = q.track;
			d[7] = q.index;
			PutAddr(&d[8], q.abs, msf, CD_PREGAP);
			PutAddr(&d[12], q.rel, msf, 0);
			n = 16;
		}

		// メディアカタログ番号。.cde は持っていないので、無効のまま 
		if (format == 0) {
			n = 48;
		}
		if (format == 2) {
			n = 24;
		}

		// ISRC。PC-FXGA は、決まった文字を返す。
		// CAUTION: TCval（有効ビット）を立てるかは、資料にない 
		if ((format == 0) || (format == 3)) {
			u32 p = (format == 0) ? 32 : 8;
			d[p] = 0x80;
			memcpy(&d[p + 1], "FX-98IF", 7);
		}
		if (format == 3) {
			ICdMedia::TRACK ti;
			if ((cdb[6] < 1) || !mMedia->trackInfo(cdb[6] - 1, &ti)) {
				Fail(SENSE_ILLEGAL_REQUEST, SUB_INVALID_PARAMETER);
				return;
			}
			d[5] = (3 << 4) | (ti.isData ? 0x04 : 0x00);		// ADR=3（ISRC） 
			d[6] = cdb[6];
			n = 24;
		}
	}
	d[2] = (u8)((n - 4) >> 8);
	d[3] = (u8)(n - 4);
	Respond(d, n, alloc);
}
//--------------------------------------------------------------------------------------------------
// CmdReadSubcodeQ
// Desc		: READ SUBCODE-Q（DDh。SCSICMD.TXT 1-36）。演奏の状態と位置を 10 バイトで返す 
//			: CAUTION: 数値の表現は、資料に書かれていない。ほかの専用命令（D8h、D9h、DEh）と同じ BCD にしている 
//			: CAUTION: CONTROL は上位 4 ビットとだけある。下位は、サブコードの並びのとおり ADR=1 にしている 
// Param	: CDB 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::CmdReadSubcodeQ(const u8 *cdb)
{
	if (!Ready()) {
		return;
	}
	SUBQ q;
	GetSubQ(&q);

	u8 d[10];
	switch (mAudioState) {
	case AUDIO_PLAY:	d[0] = 0x00; break;
	case AUDIO_PAUSE:	d[0] = mAudioSearched ? 0x02 : 0x01; break;
	default:			d[0] = 0x03; break;
	}
	d[1] = (u8)((q.control << 4) | 1);
	d[2] = (q.track == 0xaa) ? 0xaa : ToBcd(q.track);
	d[3] = ToBcd(q.index);

	u32 m, s, f;
	d[4] = ToBcd(q.rel / (60 * 75));
	d[5] = ToBcd((q.rel / 75) % 60);
	d[6] = ToBcd(q.rel % 75);
	LbaToMsf(q.abs, &m, &s, &f);
	d[7] = ToBcd(m);
	d[8] = ToBcd(s);
	d[9] = ToBcd(f);
	Respond(d, sizeof(d), cdb[1] & 0x1f);
}
//--------------------------------------------------------------------------------------------------
// GetSubQ
// Desc		: いまの演奏位置を、トラックの番号と、先頭からの位置にする 
//			: CAUTION: インデックスは 0 か 1 だけ。2 以上は、ディスクの情報にないので 1 になる 
//			: CAUTION: 読み取りの命令で動いた頭の位置は、入れていない 
// Param	: 出力先 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::GetSubQ(SUBQ *q)
{
	u32 n = mMedia->trackCount();
	u32 lba = mAudioCur;
	q->abs = lba;

	for (u32 i = 0; i < n; i++) {
		ICdMedia::TRACK t;
		if (!mMedia->trackInfo(i, &t)) {
			break;
		}
		if (lba >= t.startLba + t.length) {
			continue;
		}
		q->control = t.isData ? 0x04 : 0x00;
		q->track = (u8)(i + 1);

		// ギャップにいるときは、次のトラックのインデックス 0。先頭までの残りを返す 
		bool gap = (lba < t.startLba);
		q->index = gap ? 0 : 1;
		q->rel = gap ? (t.startLba - lba) : (lba - t.startLba);
		return;
	}

	// リードアウト 
	q->control = 0;
	q->track = 0xaa;
	q->index = 1;
	q->rel = (lba > mMedia->sectorCount()) ? (lba - mMedia->sectorCount()) : 0;
}
//--------------------------------------------------------------------------------------------------
// ResolveAudioAddr
// Desc		: D8h/D9h のアドレス指定を論理ブロックにする。TNO は演奏終了に使えるよう、
//			: トラック数+1 以降をリードアウトとして扱う 
// Param	: TYPE 
//			: アドレス 4 バイト 
//			: 論理ブロック（出力）
// Return	: true=成功 
//--------------------------------------------------------------------------------------------------
bool Cdrom::ResolveAudioAddr(u8 type, const u8 *addr, u32 *lba)
{
	if (type == 2) {
		u32 tno = FromBcd(addr[0]);
		ICdMedia::TRACK ti;
		if (tno < 1) {
			return (false);
		}
		if ((tno > mMedia->trackCount()) || !mMedia->trackInfo(tno - 1, &ti)) {
			*lba = mMedia->sectorCount();
			return (true);
		}
		*lba = ti.startLba;
		return (true);
	}
	return (ResolveAddr(type, addr, lba));
}
//--------------------------------------------------------------------------------------------------
// CheckAudioStart
// Desc		: 演奏開始位置がオーディオか調べる。データならエラーにする。D8h だけが使う。
//			: 47h、48h、49h、A9h は、CD エミュレータではデータもそのまま音になる。
//			: CAUTION: D8h がどうなるかは、CD エミュレータの資料にないので、本物のドライブと同じにしている 
// Param	: 演奏開始 LBA 
// Return	: true=オーディオ 
//--------------------------------------------------------------------------------------------------
bool Cdrom::CheckAudioStart(u32 lba)
{
	ICdMedia::TRACK ti;
	if (!FindTrack(lba, &ti) || ti.isData) {
		Fail(SENSE_MEDIUM_ERROR, SUB_NOT_AUDIO_TRACK);
		return (false);
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// StartAudio
// Desc		: 演奏を始める（または PAUSE で待つ）
// Param	: 開始 LBA 
//			: 終了 LBA（手前まで）
//			: true=演奏、false=PAUSE 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::StartAudio(u32 start, u32 end, bool play)
{
	mAudioStart = start;
	mAudioCur = start;
	mAudioEnded = false;
	mAudioSearched = false;
	mAudioLba = start;
	mAudioEnd = end;
	mAudioPos = C62EMU_CD_DA_FRAMES;	// 最初のセクターを読ませる 
	mAudioAcc = 0;
	mAudioRepeat = false;
	mAudioMute = false;
	mAudioState = play ? AUDIO_PLAY : AUDIO_PAUSE;

	MoveHead(start);
	mAudioWait = ((mSectorTime != 0) && (mReadyTime > mClock)) ? (u32)((mReadyTime - mClock) / 1000) : 0;
}
//--------------------------------------------------------------------------------------------------
// StopAudio
// Desc		: 演奏を止める 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Cdrom::StopAudio()
{
	mAudioState = AUDIO_STOP;
	mAudioEnded = false;
	mAudioSearched = false;
	mAudioPos = C62EMU_CD_DA_FRAMES;
	mAudioAcc = 0;
	mAudioRepeat = false;
	mAudioMute = false;
	mAudioLba = 0;
	mAudioEnd = 0;
	mAudioStart = 0;
	mAudioWait = 0;
}

}	// scsi
}	// c62emu
