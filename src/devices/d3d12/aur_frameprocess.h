//--------------------------------------------------------------------------------------------------
// File		: aur_frameprocess.h
// Desc		: Aurora フレームプロセス シェーダーグルー 
//			: PEのバッファプロセス。Frame Buffer 0/1、Z buffer、PE_PROCESSのキューを持つ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_AUR_FRAMEPROCESS_H__
#define	__C62EMU_AUR_FRAMEPROCESS_H__

#include "common/types.h"
#include "render/d3d12/d3d12_graphics.h"
#include "render/d3d12/computebuffer.h"
#include "render/d3d12/constantbuffer.h"
#include "videotransfer.h"
#include <vector>

// 解像度 
#define	AUR_BUFF_W				(256)
#define	AUR_BUFF_H				(256)

// PE_PROCESSのキューの大きさ。ビデオ転送（1画面）までに溜まる数より十分多くしておく 
#define	AUR_QUEUE_MAX			(8192)

// 三角形が使えない数。クリアのために空けておく 
#define	AUR_QUEUE_RESERVE		(16)

// Put imageのイメージを置くバッファの大きさ（ワード数）。
// 1画面分に溜まるイメージの量より十分多くしておく 
#define	AUR_IMAGE_MAX			(65536)

// 1画面（ビデオ転送の間）に溜められるRead pixelの数 
#define	AUR_READ_MAX			(320 * 240)

// テクスチャのスナップショットを置くバッファ。1スナップショット = 1バンク（256x256テクセル、2テクセル/ワード）。
// 1画面分に溜まる、書き換え後のバンクの数より十分多くしておく 
#define	AUR_TEXTURE_SLOTS		(64)
#define	AUR_TEXTURE_WORDS		(256 * 256 / 2)

// PE_PROCESS::texSlotの特別な値 
#define	AUR_TEXTURE_NONE		(0xfffffffe)	// テクスチャなし 
#define	AUR_TEXTURE_FULL		(0xfffffffd)	// スナップショットの置き場が満杯（シェーダーには渡さない）
#define	AUR_TEXTURE_MISSING		(0xffffffff)	// テクスチャ付きだが、バンクが実機のサイズの外（全テクセルが透明）

// スプライトのデータを置くバッファ（ワード数）。起動1回分は、レコード（スプライト1個 = AUR_SPRITE_WORDS）を並べ、
// そのあとにFnc 4の行パラメータ（1行 = 2ワード）を置く。
// 1画面（ビデオ転送の間）に溜まる量より十分多くしておく 
#define	AUR_SPRITE_WORDS		(10)
#define	AUR_SPRITE_DATA_MAX		(131072)

// 衝突判定の結果のフィールド数（CD result register 0、1の4bit x 8）
#define	AUR_CD_FIELDS			(8)

// 物理バッファの画素数 
#define	AUR_PIXELS				(AUR_BUFF_W * AUR_BUFF_H)

// Read pixelの座標が、有効でないときの印（物理画素の位置の代わり）
#define	AUR_READ_INVALID		(0xffffffff)

// PE frame control registerのBSL（Buffer select）
#define	AUR_FC_BSL_BUFFER0		(0)			// Buffer 0をfrontにする
#define	AUR_FC_BSL_BUFFER1		(1)			// Buffer 1をfrontにする
#define	AUR_FC_BSL_SWAP			(2)			// frontとbackを入れ替える
#define	AUR_FC_BSL_NONE			(3)			// 切替えをしない

namespace c62emu {

class AurFrameProcess {
public:
	enum {
		PE_PROCESS_TRIANGLE = 0,
		PE_PROCESS_CLEAR = 1,
		PE_PROCESS_INVALIDATE = 2,		// PVLDを全画素「未描画」にし、Display buffer[15..14]をクリアする（Hidden clear）
		PE_PROCESS_FILL = 3,			// Fill buffer
		PE_PROCESS_PUT = 4,				// Put image
		PE_PROCESS_READ = 5,			// Read pixel
		PE_PROCESS_CLEAR_TEXTURE = 6,	// テクスチャからのコピーでクリア（CWT）
		PE_PROCESS_SPRITE = 7,			// スプライト（Sprite Controller。起動1回分）
		PE_PROCESS_LINE = 8				// 線分（Poly line、Line list。tri.p[0]からp[1]。p[2]にはp[1]を入れる）
	};

	// コンピュートの実行モード（CONTROL::mode。シェーダーのMODE_*と同じ）。
	// プローブは、衝突判定の結果を、実際の描画より先に求めるための、試し描き。実際のバッファは変えない 
	enum {
		MODE_REAL = 0,				// 実際のバッファへ描く 
		MODE_PROBE = 1,				// プローブ用のバッファへ描く 
		MODE_COPY_TO_PROBE = 2		// 実際のバッファを、プローブ用のバッファへコピーする 
	};

	// スプライト1個のレコード（AUR_SPRITE_WORDSワード）。シェーダーの読み方と同じ並び 
	//   [0] flags : bit0=左右反転、bit1=上下反転、bit2=PDD、bit3=Z比較、bit4=Z書き込み、bit5=衝突判定(CDEN)、
	//               bit11:8=Flag set、bit14:12=CDres.idx、bit19:16=Fnc、bit23:20=Flag check
	//   [1] dispX（下位16bit、符号つき）| dispY<<16（符号つき）
	//   [2] dispW | dispH<<16（1〜256）
	//   [3] srcW | srcH<<16（1〜256）
	//   [4] srcX | srcY<<16
	//   [5] Z
	//   [6] xOff（符号つき）| yOff<<16（符号つき）
	//   [7] xScan（符号つき）| yScan<<16（符号つき）
	//   [8] Fnc 4の行パラメータの位置。pushSprites()に渡すときは行番号（先頭から数える）。
	//       積んだあとは、SpriteDataバッファ内のワード位置 
	//   [9] テクスチャのスナップショットの番号 
	enum {
		SPRITE_FLAG_HFLIP = (1 << 0),
		SPRITE_FLAG_VFLIP = (1 << 1),
		SPRITE_FLAG_PDD = (1 << 2),
		SPRITE_FLAG_ZCMP = (1 << 3),
		SPRITE_FLAG_ZWEN = (1 << 4),
		SPRITE_FLAG_CDEN = (1 << 5)
	};

	// TEが作ったセットアップ済み三角形 
	// シェーダー（AurFrameProcess.csh）のTRIANGLEと同じ並び。96バイト
	struct TRIANGLE {
		struct POINT {
			s32 dx, dy;	// デバイス座標 
			s32 z;
			u16 c;
			u16 light;	// ライトによる明るさの倍率（1.0.15）。C62EMU_AUR_LIGHT_NONEはライトなし（下位15bitはIの小数部）
			s32 rw;		// 1/W。テクスチャのu、vの透視補正に使う 
			u32 uv;		// テクスチャ座標（小数部8bit）。u | v<<16 
		} p[3];
		s32 minX, minY;	// バウンディングボックス（クリップ後） 
		s32 maxX, maxY;
		u32	area;		// 三角形の面積（クリップ前）
		u32	pixels;		// 描画される画素数見積もり（クリップ後）
	};

	// PEがバッファに対して順に行う処理 
	// シェーダーのPE_PROCESSと同じ並び。208バイト
	struct PE_PROCESS {
		u32	kind;			// PE_PROCESS_TRIANGLE / PE_PROCESS_CLEAR 
		u32	buffer;			// 描き込み先のバッファ（積んだ時点のback）
		u32	mask;			// TRIANGLEはPE mask register、CLEARはPE clear mask register（16bit）
		u32	peTarget;		// TRIANGLEのとき。PE target register（積んだ時点の値）
		u32	peControl;		// TRIANGLEのとき。PE control register（積んだ時点の値）
		u32	dpctl;			// TRIANGLEのとき。Display control register（積んだ時点の値）
		u32	icMask;			// TRIANGLEのとき。PE I-C mask register（積んだ時点の値）
		u32	teControl;		// TRIANGLEのとき。TE control register（積んだ時点の値）
		u32	meshPattern;	// TRIANGLEのとき。TE mesh pattern register（積んだ時点の値）
		u32	clearColor;		// CLEARのとき。PE clear color value register（16bit）
		u32	clearZ;			// TRIANGLE（Hidden clear中のZ比較）とCLEAR。PE clear Z value register（16bit）
		u32	flashIc;		// TRIANGLEのとき。PE flash IC value register（積んだ時点の値）
		u32	left;			// FILL / PUTのとき。矩形（論理座標）
		u32	top;
		u32	right;
		u32	bottom;
		u32	imageOffset;	// PUTのとき。イメージバッファ内の先頭（ワード）
		u32	imageCount;		// PUTのとき。イメージのワード数 
		u32	imageMode;		// PUTのとき。0=[d]の並び（Zはclear Zの欄にdefault Z）、1=[d,z]の並び 
		u32	texSlot;		// TRIANGLEのとき。テクスチャのスナップショットの番号。AUR_TEXTURE_NONE/MISSINGもある 
		u32	cwtSlot[8];		// CLEAR_TEXTUREのとき。バンクグループの各バンクのスナップショットの番号（左上から右へ、下へ）
		TRIANGLE	tri;	// TRIANGLEのとき 
	};

	AurFrameProcess(GraphicsContext *gfxContext);
	virtual ~AurFrameProcess();
	
	s32 init(ID3D12Device *dev);
	s32 shutdown();

	// 処理を積む 
	bool pushTriangle(
		const TRIANGLE *tri,
		u16 peMask,
		u16 peTarget,
		u16 peControl,
		u16 peClearZ,
		u16 dpctl,
		u16 icMask,
		u16 teControl,
		u16 meshPattern,
		u16 flashIc,
		u32 texture);
	bool pushLine(
		const TRIANGLE *tri,
		u16 peMask,
		u16 peTarget,
		u16 peControl,
		u16 peClearZ,
		u16 dpctl,
		u16 icMask,
		u16 teControl,
		u16 meshPattern,
		u16 flashIc);
	bool pushFillBuffer(
		u16 left, u16 top, u16 right, u16 bottom, u16 d, u16 z, u16 peMask, u16 peTarget);
	bool pushPutImage(
		u16 left, u16 top, u16 right, u16 bottom,
		const u16 *data, u32 words, bool withZ, u16 defaultZ, u16 peTarget);
	bool pushReadPixel(u32 pos);

	// スプライトの起動1回分を積む。描き込み先は、いまのbackになる。
	// recordsは、AUR_SPRITE_WORDSワード x count（[8]は行番号）。rowsは、Fnc 4の行パラメータ（2ワード/行）。
	// window（論理座標。両端を含む）はこの起動の全スプライトに共通。
	// 戻り値は、積めたら真。キューかスプライトのバッファが満杯なら偽（捨てる）
	bool pushSprites(
		const u32 *records, u32 count, const u32 *rows, u32 rowCount,
		u16 left, u16 top, u16 right, u16 bottom,
		u16 peControl, u16 icMask, u16 dpctl, u16 clearZ);

	// 衝突判定。いま最後に積んだスプライトの起動（PE_PROCESS）の結果を、GPUで求めて返す。
	// 実際のバッファ（Frame Buffer、Z Buffer）は変えない。プローブ用のバッファへ、前回の続きから積んだ処理を適用して、
	// その結果を使う（プローブ用のバッファは、フレームの最初のプローブのとき、実際のバッファからコピーする。clearQueue()で無効になる）。
	// 結果は、CD result registerの並び（フィールドiが bit4i+3:4i）の32bit。待つ。
	// 戻り値は、0=成功、-1=失敗 
	s32 probeCollision(bool wide, u32 *result);

	// テクスチャのスナップショットを追加する（バンクの256x256テクセル）。
	// 戻り値は、スナップショットの番号。置き場が満杯なら-1 
	s32 addTexture(const u16 *bank);

	// Read pixel。エントリの数と、結果の読み戻し 
	// issueReadCopy()は、積んだエントリの結果を、読み戻し用バッファ（destIndex面）へコピーするよう命令する。
	// dispatch()してsignal()するだけで、待たない。完了は、readDone()でポーリングする 
	s32 issueReadCopy(u32 destIndex, u32 entryCount);

	// DTT（Display to Texture copy）。いまのbackのDisplay buffer（物理256x256、u32/画素）を、
	// DTT用の読み戻しバッファ（destIndex面。2面）へコピーするよう命令する。
	// いま積まれているPE_PROCESSは適用しない（積んだ処理は、dispatch()が適用する）。待たない。
	// 完了は、displayCopyDone()でポーリングする 
	s32 issueDisplayCopy(u32 destIndex);
	bool displayCopyDone();				// 待たない 
	void waitDisplayCopy();				// 終わるまで待つ 
	bool fetchDisplayCopy(u32 destIndex, u16 *out);	// 完了後に、画素（下位16bit）を読む。AUR_PIXELS個 
	bool readDone();					// 待たない 
	void waitRead();					// 終わるまで待つ 
	bool fetchReadResults(u32 destIndex, u32 entryCount, u32 *out);	// 完了後に、各エントリの結果を読む 

	// CWT（Clear with Texture。BCM=10）の指定。swap()のcwtに渡す 
	struct CWT {
		u16	peControl;		// PE control register（C12M）
		u16	icMask;			// PE I-C mask register
		u16	clearTexture;	// PE clear texture select register（ISFT）
		u16	xOffset;		// PE CWT X offset register
		u16	yOffset;		// PE CWT Y offset register
		u32	slot[8];		// バンクグループの各バンクのスナップショットの番号 
	};
	// cwtは、BCM=10のときだけ渡す（それ以外はnullptr）。渡したときは、clearより優先する 
	void swap(
		u32 bsl, bool clear, u16 clearColor, u16 clearMask, u16 clearZ, bool hidden, const CWT *cwt);

	// 積んだ処理をGPUへ送る。draw()の前に1回呼ぶ 
	s32 upload();
	s32 draw(u32 first, u32 count, bool wide);

	inline void clearQueue() {
		mQueue.clear();
		mImageData.clear();
		mReadEntries.clear();
		mTextureData.clear();
		mSpriteData.clear();
		mProbeValid = false;
		mProbeDone = 0;
	}

	inline u32 readEntryCount() {
		return ((u32)mReadEntries.size());
	}
	inline u32 copyBytes() {
		return (mCopyBytes);
	}
	inline ID3D12Resource *readback(u32 index) {
		return (mReadback[index]);
	}
	inline u32 copyDest() {
		return (mCopyDest);
	}
	inline bool hasDisplayCopy() {
		return (mDttCopy);
	}
	inline u32 displayCopySrc() {
		return (mDttSrc);
	}
	inline ID3D12Resource *displayReadback(u32 index) {
		return (mDttReadback[index]);
	}
	inline u32 displayCopyDest() {
		return (mDttDest);
	}
	inline u32 queued() {
		return ((u32)mQueue.size());
	}
	inline u32 front() {
		return (mFrameBack ^ 1);
	}
	inline u32 back() {
		return (mFrameBack);
	}

	inline ComputeBuffer *buff(s32 index) {
		return (mFrameBuff[index]);
	}
	inline ComputeBuffer *zbuff() {
		return (mZBuff);
	}
	inline ComputeBuffer *processBuff() {
		return (mProcessBuff);
	}
	inline ComputeBuffer *textureBuff() {
		return (mTextureBuff);
	}
	inline ComputeBuffer *imageBuff() {
		return (mImageBuff);
	}
	inline ComputeBuffer *probeBuff(s32 index) {
		return (mProbeBuff[index]);
	}
	inline ComputeBuffer *probeZBuff() {
		return (mProbeZ);
	}
	inline ComputeBuffer *cdBuff() {
		return (mCdBuff);
	}
	inline ComputeBuffer *spriteBuff() {
		return (mSpriteBuff);
	}
	inline ComputeBuffer *readBuff() {
		return (mReadBuff);
	}
	inline ComputeBuffer *pixStartBuff() {
		return (mPixStart);
	}
	inline ComputeBuffer *pixListBuff() {
		return (mPixList);
	}
	inline ConstantBuffer *control() {
		return (mCtl);
	}

private:
	s32 InitBuffers(ID3D12Device *dev);
	bool PushPrimitive(
		u32 kind,
		const TRIANGLE *tri,
		u16 peMask,
		u16 peTarget,
		u16 peControl,
		u16 peClearZ,
		u16 dpctl,
		u16 icMask,
		u16 teControl,
		u16 meshPattern,
		u16 flashIc,
		u32 texture);
	s32 ApplyProcesses(u32 first, u32 count, bool wide, u32 mode, u32 cdTarget);

	// 描画コンピュート本体 
	class Processor : public VideoTransfer {
	public:
		Processor(GraphicsContext *gfxContext, AurFrameProcess *owner);
		virtual ~Processor();
	protected:
		virtual void BuildTables(RootSignature *rootSig) override;
		virtual void BindResources(ID3D12GraphicsCommandList *list) override;
		virtual void BarrierResources(CommandContext *cmd) override;
	private:
		AurFrameProcess	*mOwner;
	};

	// 定数バッファ。シェーダー（AurFrameProcess.csh）のControlと同じ並び 
	//   mode: MODE_REAL / MODE_PROBE / MODE_COPY_TO_PROBE 
	//   cdTarget: 衝突判定の結果を集めるPE_PROCESSの番号+1。0=集めない 
	struct CONTROL {
		u32	first;
		u32 count;
		u32	wide;
		u32	mode;
		u32	cdTarget;
		u32	padding[3];
	};
	GraphicsContext	*mGfxContext;
	Processor		*mCompute;
	ConstantBuffer	*mCtl;
	ComputeBuffer	*mProcessBuff;	
	ComputeBuffer	*mPixStart;			// 画素ごとのエントリの先頭（u32 x (AUR_PIXELS+1)）
	ComputeBuffer	*mPixList;			// 画素ごとにまとめたエントリ番号 
	ComputeBuffer	*mImageBuff;		// Put imageのイメージ（u32/ワード）
	ComputeBuffer	*mTextureBuff;		// テクスチャのスナップショット（u32/2テクセル）
	ComputeBuffer	*mFrameBuff[2];		// Frame Buffer
	ComputeBuffer	*mZBuff;			// Z Buffer
	ComputeBuffer	*mReadBuff;			// Read pixelのエントリ（2 x u32/件）
	ComputeBuffer	*mSpriteBuff;		// スプライトのレコードと行パラメータ（u32/ワード）
	ComputeBuffer	*mProbeBuff[2];	// 衝突判定のプローブ用（Frame Buffer 0/1のコピー）
	ComputeBuffer	*mProbeZ;			// プローブ用（Z Bufferのコピー）
	ComputeBuffer	*mCdBuff;			// 衝突判定の結果（u32 x AUR_CD_FIELDS）
	bool			mProbeValid;		// プローブ用のバッファが、このフレームの実際のバッファのコピーになっている 
	u32				mProbeDone;		// プローブ用のバッファに適用済みのPE_PROCESSの数 
	ID3D12Resource	*mReadback[2];		// Read pixelの結果の読み戻し先（READBACKヒープ。エントリと同じ並び）
	u32				mCopyBytes;			// dispatch()の最後にコピーするバイト数。0=コピーなし 
	u32				mCopyDest;			// そのコピーの先の面 
	ID3D12Resource	*mDttReadback[2];	// DTTのDisplay bufferの読み戻し先（READBACKヒープ。u32/画素）
	bool			mDttCopy;			// dispatch()の最後に、Display bufferをコピーする 
	u32				mDttSrc;			// そのコピー元のバッファ 
	u32				mDttDest;			// そのコピー先の面 
	bool			mDttInFlight;		// issueDisplayCopy()したdispatchが、まだ完了を確認されていない 
	bool			mReadInFlight;		// issueRead()したdispatchが、まだ完了を確認されていない 
	u32	mFrameBack;						// 描き込み先のバッファ。frontはその反対 
	std::vector<PE_PROCESS>	mQueue;
	std::vector<u32>	mReadEntries;	// Read pixelのエントリ。物理画素の位置（AUR_READ_INVALIDは範囲外）
	std::vector<u32>	mImageData;		// Put imageのイメージ。キューと同じ寿命 
	std::vector<u32>	mTextureData;	// テクスチャのスナップショット。キューと同じ寿命。AUR_TEXTURE_WORDS/件
	std::vector<u32>	mSpriteData;	// スプライトのレコードと行パラメータ。キューと同じ寿命 
};
}	// c62emu

#endif	// __C62EMU_AUR_FRAMEPRCESS_H__
		
