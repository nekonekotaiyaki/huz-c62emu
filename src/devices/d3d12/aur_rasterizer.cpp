//--------------------------------------------------------------------------------------------------
// File		: aur_rasterizer.cpp
// Desc		: Aurora シェーダーグルー（IAurRasterizerの窓口とビデオ出力）
//--------------------------------------------------------------------------------------------------
#include "aur_rasterizer.h"
#include "common/logger.h"
#include "devices/d3d12/shader/devices_shader_generated.h"
#include <stdio.h>

// PE target registerのRBSEL（Z bufferを読む） 
#define	AUR_PE_TARGET_RBSEL_Z	(1 << 0)


// 正規スクリーン座標(xs, ys, zs)は 1.0.15（32768 = 1.0）。
// 画面に映る範囲は -1.0 <= xs < 1.0（上端は限りなく1.0に近い値）。
// 論理領域(-7.0 <= x < 8.0 など)は、16bitに切り詰める前の値に対する範囲と解釈している。
// そのためRasterVertexのx, y, zはs32で、切り詰め前の値を受け取る。
// CAUTION: この解釈はマニュアルの記述から推測したもの。確認できていない 
#define	AUR_XS_FRAC_BITS		(15)
#define	AUR_XS_ONE				(1 << AUR_XS_FRAC_BITS)
#define	AUR_NSC_MIN_XY			(-7 * AUR_XS_ONE)			// -7.0 <= x, y
#define	AUR_NSC_MAX_XY			(8 * AUR_XS_ONE)			// x, y < 8.0
#define	AUR_NSC_MIN_Z			(-17 * AUR_XS_ONE / 2)		// -8.5 <= z
#define	AUR_NSC_MAX_Z			(7 * AUR_XS_ONE)			// z <= 7.0
#define	AUR_DEV_MIN				(-4088)
#define	AUR_DEV_MAX				(4096)

// display control registerのクリアモード 
#define AUR_DPCTL_BCM_MASK		(3 << 9)	// BCM Mask
#define AUR_DPCTL_BCM3			(3 << 9)	// Buffer Clear Mode
#define AUR_DPCTL_BCM2			(2 << 9)	// Buffer Clear Mode
#define AUR_DPCTL_BCM1			(1 << 9)	// Buffer Clear Mode
#define AUR_DPCTL_BCM0			(0 << 9)	// Buffer Clear Mode
#define AUR_DPCTL_HCE			(1 << 7)	// Hidden Clear Enable
 
// PE frame control registerのBSL（Buffer select）。値はaur_frameprocess.hのAUR_FC_BSL_*
#define	AUR_FC_BSL_SHIFT		(1)
#define	AUR_FC_BSL_MASK			(3 << 1)

// PE control registerのWDM（Wide display mode）。320x200 
#define	AUR_PE_CR_WDM			(1 << 11)

// TE control registerのBCE（Backface Cull Enable）
#define	AUR_CR_BCE				(1 << 2)
 
// 表は反時計回り(CCW)で定義する（マニュアル）。
// デバイス座標はyが下向きなので、画面上でCCWの三角形は外積(cross)が負になる。
// 外積がこの符号なら裏向き（時計回り）としてカルする。
// scy が負（通常の設定。例: scx=128, scy=-128）であることが前提。
// CAUTION: 向きの判定をデバイス座標と正規スクリーン座標のどちらで行うかは未確認 
#define	AUR_BACKFACE_CROSS_SIGN	(+1)

// TE control registerのSOVF（Skip overflow check）。1で、論理領域のチェックを行わない
#define	AUR_CR_SOVF				(1 << 3)

// TE control registerのRJM（Reject mode）
// 2頂点または3頂点のx,yが重なったとき、0=描画せず破棄、1=描画する 
#define	AUR_CR_RJM				(1 << 9)

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// ScaleFrac
// Desc		: (scale * v) >> 15 を32bitのまま求める。scaleは1.15.0（s16）、vは1.0.15
//			: v = vi * 32768 + vf と分けると、(scale * v) >> 15 = scale * vi + ((scale * vf) >> 15)
//			: になり、算術右シフトの結果も元の式と同じになる
// Param	: スケール
//			: 値
// Return	: 整数に直した値
//--------------------------------------------------------------------------------------------------
static s32 ScaleFrac(s32 scale, s32 v)
{
	s32 vi = v >> AUR_XS_FRAC_BITS;				// 整数部（算術右シフト）
	s32 vf = v & (AUR_XS_ONE - 1);				// 小数部（0..32767）
	return (scale * vi + ((scale * vf) >> AUR_XS_FRAC_BITS));
}

//--------------------------------------------------------------------------------------------------
// AurRasterizer
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AurRasterizer::AurRasterizer(GraphicsContext *gfxContext)
{
	mGfxContext = gfxContext;	// 破棄してはならない 
	mCompute = nullptr;
	mFrame = nullptr;
	mPE = nullptr;
	mTexSrc = nullptr;
	for (s32 i = 0; i < 32; i++) {
		mTexVersion[i] = 0;
		mTexSlot[i] = -1;
		mTexSlotVersion[i] = 0;
	}
	mDBuff[0] = nullptr;
	mDBuff[1] = nullptr;
	mCtl = nullptr;
	mBack = 0;
	mDropped = 0;
	mSwapsInFrame = 0;
	mDttUsed[0] = false;
	mDttUsed[1] = false;
	mBatchBase = 0;
	mReadGpu = 0;
	mDest = 0;

	// リセット直後のPEレジスタ。swap()が呼ばれるまでの出力に使う 
	mFrameReg.dpctl = 0;
	mFrameReg.peControl = 0x0200;
	mFrameReg.icMask = 0x0e3f;
	mFrameReg.shiftY = 0;

	// frontはBuffer 1（AurFrameProcessのリセット直後のbackはBuffer 0）
	for (s32 i = 0; i < AUR_VCE_VERTICAL_RESO; i++) {
		mRaster[i].front = 1;
		mRaster[i].pos = 0;
		mRaster[i].dpctl = 0;
		mRaster[i].clearColor = 0;
		mRaster[i].clearMask = 0xffff;
		mRaster[i].overlayLut[0] = 0;
		mRaster[i].overlayLut[1] = 0;
		mRaster[i].overlayLut[2] = 0;
	}
}
//--------------------------------------------------------------------------------------------------
// ~AurRasterizer
// Desc		: デストラクタ 
// Param	: グラフィックスコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AurRasterizer::~AurRasterizer()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化処理 
// Param	: ID3D12Device*
// Reteurn	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AurRasterizer::init(ID3D12Device *dev)
{
	s32 result = InitBuffers(dev);
	if (result < 0) {
		return (-1);
	}

	// バッファへの描画 
	mFrame = new AurFrameProcess(mGfxContext);
	result = mFrame->init(dev);
	if (result < 0) {
		return (-1);
	}

	// 1=ラスタ=1グループ（256スレッド）
	VideoTransfer::INIT_PARAM initParam = {1, AUR_BUFF_H, 1};
	Rasterizer *computeAur = new Rasterizer(mGfxContext, this);
	result = computeAur->init(dev, gAurRasterizerCsh, gAurRasterizerCshSize, &initParam);
	if (result < 0) {
		delete computeAur;
		C62EMU_LOG_ERROR("devices", "AurRasterizer: failed to initialize Rasterizer.");
		return (-1);
	}
	mCompute = computeAur;

	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 終了処理 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 AurRasterizer::shutdown()
{
	if (mCompute) {
		delete mCompute;
		mCompute = nullptr;
	}
	if (mFrame) {
		delete mFrame;
		mFrame = nullptr;
	}
	if (mCtl) {
		delete mCtl;
		mCtl = nullptr;
	}
	for (s32 i = 0; i < 2; i++) {
		if (mDBuff[i]) {
			delete mDBuff[i];
			mDBuff[i] = nullptr;
		}
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// dispatch
// Desc		: ビデオ出力 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AurRasterizer::dispatch()
{
	// kickVideo()から呼ばれる。実機でフレーム中に済んでいたことを、ここでまとめて行う。
	// 実機の流れ：描画（PE）は積まれた順に進み、表示（ビデオ出力）はラスターごとに、
	// そのラスターの時点のfrontを読む。両者は独立している。
	// ここでは、frontが切り替わるラスターで区間を分け、区間ごとに
	//   1. その区間の先頭ラスターの時点までのPE_PROCESSを、バッファへ適用する（描画）
	//   2. その区間のラスターを、frontから転送する（ビデオ出力）
	// を順に行う。区間の中ではfrontは変わらず、PE_PROCESSはbackにしか書かないため、競合しない。
	// 最後に、残りのPE_PROCESSを適用して、キューを空にする。
	// 描画の進み具合は、PE_PROCESSを積んだ位置（latchRaster()でラッチしたpos）で近似している 
	if (mDropped > 0) {
		C62EMU_LOG_WARN("devices", "AurRasterizer::dispatch(): PE process queue is full. Triangles were dropped.");
		mDropped = 0;
	}

	// このdispatch()で、積んだ処理がすべて適用される 
	mSwapsInFrame = 0;

	// フレーム描画用パラメータ転送 
	s32 result = mFrame->upload();
	if (result < 0) {
		return (-1);
	}

	// フレーム描画 
	const u32 total = mFrame->queued();
	const bool wide = (mFrameReg.peControl & AUR_PE_CR_WDM) != 0;
	u32 done = 0;
	u32 y = 0;
	while (y < AUR_VCE_VERTICAL_RESO) {
		const RASTER *r = &mRaster[y];
		u32 end = y + 1;
		while ((end < AUR_VCE_VERTICAL_RESO)
			&& (mRaster[end].front == r->front)
			&& (mRaster[end].dpctl == r->dpctl)
			&& (mRaster[end].clearColor == r->clearColor)
			&& (mRaster[end].clearMask == r->clearMask)
			&& (mRaster[end].overlayLut[0] == r->overlayLut[0])
			&& (mRaster[end].overlayLut[1] == r->overlayLut[1])
			&& (mRaster[end].overlayLut[2] == r->overlayLut[2])) {
			end++;
		}

		// 区間の先頭ラスターの時点までを描く 
		u32 pos = (mRaster[y].pos < total) ? mRaster[y].pos : total;
		if (pos > done) {
			result = mFrame->draw(done, pos - done, wide);
			if (result < 0) {
				return (-1);
			}
			done = pos;
		}

		// 区間のビデオ出力 
		result = TransferLines(r, y, end);
		if (result < 0) {
			return (-1);
		}
		y = end;
	}

	// 残りを描く 
	if (total > done) {
		result = mFrame->draw(done, total - done, wide);
		if (result < 0) {
			return (-1);
		}
	}

	// Read pixelがあれば、結果の読み戻しを命令する（待たない）。結果は、1フレーム後から、pullReadBack()が返す。
	// 値は、シェーダーが、PE_PROCESSの順序の位置で書いたもの。描画は、dispatchSyncで終わっている 
	IssueReadBatch();
	mFrame->clearQueue();
	for (s32 i = 0; i < 32; i++) {
		mTexSlot[i] = -1;
	}

	// 出力面を適用 
	swapDBuff();

	// 次の画面のラスターは、いまのfrontで始まる。latchRaster()で上書きされる 
	for (s32 i = 0; i < AUR_VCE_VERTICAL_RESO; i++) {
		LatchSlot(&mRaster[i], 0);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// readBack
// Desc		: backバッファを読み出す 
// Param	: 出力先（AUR_BUFF_W * AUR_BUFF_H の要素） 
// Return	:  0=成功  
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AurRasterizer::readBack(u32 *out)
{
	s32 result = mDBuff[mBack]->read(
		mGfxContext->transfer(),
		out,
		sizeof(u32) * AUR_BUFF_W * AUR_BUFF_H);
	return (result);
}
//--------------------------------------------------------------------------------------------------
// drawTriangle
// Desc		: 三角形をラスタライズする 
// Param	: 頂点リスト 
//			: window clip register x4
//			: window scale registger x4 
//			: TE control register
//			: TE mesh pattern register
// Return	: 描画される画素数の見積もり。リジェクトなら0
//--------------------------------------------------------------------------------------------------
u32 AurRasterizer::drawTriangle(
	const IAurRasterizer::VERTEX v[3], const s16 *clip, const s16 *st, u16 cr, u16 meshPattern)
{
	TRIANGLE tri;
	if (!SetupTriangle(&tri, v, clip, st, cr)) {
		return (0);
	}

	// テクスチャ。三角形を積む時点（コマンドを実行した時点）のバンクの内容を使う。
	// 描画中のバッファの書き換えも、積んだ順の通りに再現される 
	u32 texture = AUR_TEXTURE_NONE;
	if (v[0].tex) {
		texture = TextureSlot(mPE->textureSelect() & 0x1f);
		if (texture == AUR_TEXTURE_FULL) {
			mDropped++;
			return (0);
		}
	}

	// PE_PROCESSとして積む。描き込み先は、積んだ時点のback。
	// PE mask / target / control registerも、積んだ時点の値を使う。
	// 実機は、Pixel FIFOがPEの前段なので、FIFOに残っている画素（直前の三角形の最後の部分、
	// 最大でFIFOの深さ分）にも、レジスタ変更後の値が効く。
	// ここでは三角形単位で描くので、変更後に積まれた三角形から効く。
	// キューが満杯なら捨てる（ビデオ転送されないまま溜まった場合）。
	// 画素数の見積もりはTEの時間計算に使われるので、そのまま返す 
	bool result = mFrame->pushTriangle(
		&tri,
		mPE->mask(),
		mPE->target(),
		mPE->control(),
		mPE->clearZ(),
		mFrameReg.dpctl,
		mPE->icMask(),
		cr,
		meshPattern,
		mPE->flashIc(),
		texture);
	if (!result) {
		mDropped++;
	}
	return (tri.pixels);
}
//--------------------------------------------------------------------------------------------------
// drawLine
// Desc		: 線分をラスタライズする。PE_PROCESSとして積む（積み方は、三角形と同じ）
// Param	: 頂点リスト（2つ）
//			: window clip register x4
//			: window scale registger x4 
//			: TE control register
//			: TE mesh pattern register
// Return	: 描画される画素数の見積もり。リジェクトなら0
//--------------------------------------------------------------------------------------------------
u32 AurRasterizer::drawLine(
	const IAurRasterizer::VERTEX v[2], const s16 *clip, const s16 *st, u16 cr, u16 meshPattern)
{
	TRIANGLE tri;
	if (!SetupLine(&tri, v, clip, st, cr)) {
		return (0);
	}

	// テクスチャはない。PEのレジスタは、積んだ時点の値を使う（三角形と同じ）
	bool result = mFrame->pushLine(
		&tri,
		mPE->mask(),
		mPE->target(),
		mPE->control(),
		mPE->clearZ(),
		mFrameReg.dpctl,
		mPE->icMask(),
		cr,
		meshPattern,
		mPE->flashIc());
	if (!result) {
		mDropped++;
	}
	return (tri.pixels);
}
//--------------------------------------------------------------------------------------------------
// drawSprites
// Desc		: スプライトの描画。起動1回分を、PE_PROCESSとして1つ積む。描き込み先は、いまのback。
//			: パターンは、積む時点（キックした時点）のバンクの内容を使う 
// Param	: スプライト、個数 
//			: Fnc 4の行パラメータ、行数 
//			: Sprite window clip 
// Return	: 衝突判定の結果（CD result registerの並びの32bit。フィールドiが bit4i+3:4i）。
//			: CDenのスプライトがなければ0。結果を求めるために、GPUを待つ 
//--------------------------------------------------------------------------------------------------
u32 AurRasterizer::drawSprites(
	const SPRITE *sprites, u32 count, const SPRITE_ROW *rows, u32 rowCount, const SPRITE_WINDOW &window)
{
	// CAUTION	: PE mask / PE target（WBEN）とメッシュは効かない（スプライトはPEを通らない）。
	//			: MCがBusy（SWPの待ち、クリア中）のときにキックされても、実機のように待たず、
	//			: キックした時点のbackへ積む（ソフトは、PE syncのあとにキックする）。
	//			: 積んだスプライトの描画は、abort（SRST、フレーム同期）では取り消せない 

	if (count == 0) {
		return (0);
	}
	bool collision = false;
	std::vector<u32> records;
	records.reserve((size_t)count * AUR_SPRITE_WORDS);
	for (u32 i = 0; i < count; i++) {
		const SPRITE &s = sprites[i];

		// パターンのバンク。バンクが実機のサイズの外（全テクセルが透明）なら、描くものがない 
		const u32 slot = TextureSlot(s.bank & 0x1f);
		if (slot == AUR_TEXTURE_FULL) {
			mDropped++;
			continue;
		}
		if (slot == AUR_TEXTURE_MISSING) {
			continue;
		}
		u32 flags = (u32)(s.fnc & 0xf) << 16;
		flags |= s.hFlip ? AurFrameProcess::SPRITE_FLAG_HFLIP : 0;
		flags |= s.vFlip ? AurFrameProcess::SPRITE_FLAG_VFLIP : 0;
		flags |= s.pdd ? AurFrameProcess::SPRITE_FLAG_PDD : 0;
		flags |= s.zcmp ? AurFrameProcess::SPRITE_FLAG_ZCMP : 0;
		flags |= s.zwen ? AurFrameProcess::SPRITE_FLAG_ZWEN : 0;
		flags |= (u32)(s.flagSet & 0xf) << 8;
		if (s.cden) {
			flags |= AurFrameProcess::SPRITE_FLAG_CDEN;
			flags |= (u32)(s.cdIdx & 7) << 12;
			flags |= (u32)(s.flagChk & 0xf) << 20;
			collision = true;
		}
		records.push_back(flags);
		records.push_back((u32)(u16)s.dispX | ((u32)(u16)s.dispY << 16));
		records.push_back((u32)s.dispW | ((u32)s.dispH << 16));
		records.push_back((u32)s.srcW | ((u32)s.srcH << 16));
		records.push_back((u32)s.srcX | ((u32)s.srcY << 16));
		records.push_back((u32)s.z);
		records.push_back((u32)(u16)s.xOff | ((u32)(u16)s.yOff << 16));
		records.push_back((u32)(u16)s.xScan | ((u32)(u16)s.yScan << 16));
		records.push_back(s.rowTop);
		records.push_back(slot);
	}
	if (records.empty()) {
		return (0);
	}
	std::vector<u32> rowWords;
	rowWords.reserve((size_t)rowCount * 2);
	for (u32 i = 0; i < rowCount; i++) {
		rowWords.push_back((u32)(u16)rows[i].xOff | ((u32)(u16)rows[i].yOff << 16));
		rowWords.push_back((u32)(u16)rows[i].xScan | ((u32)(u16)rows[i].yScan << 16));
	}
	const bool result = mFrame->pushSprites(
		records.data(), (u32)(records.size() / AUR_SPRITE_WORDS),
		rowWords.data(), rowCount,
		window.left, window.top, window.right, window.bottom,
		mPE->control(), mPE->icMask(), mFrameReg.dpctl, mPE->clearZ());
	if (!result) {
		mDropped++;
		return (0);
	}

	// 衝突判定。CDenのスプライトがあるときだけ、GPUで結果を求める 
	u32 cdResult = 0;
	if (collision) {
		const bool wide = (mFrameReg.peControl & AUR_PE_CR_WDM) != 0;
		if (mFrame->probeCollision(wide, &cdResult) < 0) {
			C62EMU_LOG_ERROR("devices", "AurRasterizer::drawSprites(): collision detection failed.");
			cdResult = 0;
		}
	}
	return (cdResult);
}
//--------------------------------------------------------------------------------------------------
// fillBuffer
// Desc		: Fill buffer。矩形をDisplay bufferとZ bufferへ、指定値で埋める 
// Param	: left, top, right, bottom（論理座標）
//			: Display bufferの値 
//			: Z bufferの値 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::fillBuffer(u16 left, u16 top, u16 right, u16 bottom, u16 d, u16 z)
{
	bool result = mFrame->pushFillBuffer(
		left, top, right, bottom, d, z, mPE->mask(), mPE->target());
	if (!result) {
		mDropped++;
	}
}
//--------------------------------------------------------------------------------------------------
// putImage
// Desc		: Put image。矩形にイメージを書く 
// Param	: left, top, right, bottom（論理座標）
//			: イメージ（withZ=falseは[d]の並び、withZ=trueは[d,z]の並び）
//			: イメージのワード数 
//			: 真=Z付き 
//			: default Z（withZ=falseのとき、全画素のZになる）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::putImage(
	u16 left, u16 top, u16 right, u16 bottom,
	const u16 *data, u32 words, bool withZ, u16 defaultZ)
{
	bool result = mFrame->pushPutImage(
		left, top, right, bottom, data, words, withZ, defaultZ, mPE->target());
	if (!result) {
		mDropped++;
	}
}
//--------------------------------------------------------------------------------------------------
// readPixel
// Desc		: Read pixel。画素の値を読み出す要求を積む（結果は1フレーム後から）
// Param	: x（論理座標）
// 			: y（論理座標）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::readPixel(u16 x, u16 y)
{
	// 論理座標から、物理の位置へ。AurFrameProcess.cshの、物理から論理への変換の逆。
	// CAUTION: 座標が有効範囲の外のときの値は、マニュアルに記述がない。ここでは0を返す 
	const bool wide = (mFrameReg.peControl & AUR_PE_CR_WDM) != 0;
	u32 pos = AUR_READ_INVALID;
	if (!wide) {
		if ((x < 256) && (y < 240)) {
			pos = (u32)y * AUR_BUFF_W + x;
		}
	}
	else if ((x < 320) && (y < 200)) {
		if (x < 256) {
			pos = (u32)y * AUR_BUFF_W + x;
		}
		else {
			pos = (u32)(200 + (y >> 2)) * AUR_BUFF_W + (u32)(y & 3) * 64 + (x - 256);
		}
	}

	if (!mFrame->pushReadPixel(pos)) {
		mDropped++;
		return;
	}
	READ_ENTRY e;
	e.batch = 0;
	e.index = mReadGpu++;
	e.fixed = false;
	e.value = 0;
	e.z = (mPE->target() & AUR_PE_TARGET_RBSEL_Z) != 0;
	mReadCur.push_back(e);
}
//--------------------------------------------------------------------------------------------------
// pushReadValue
// Desc		: 値が分かっているRead pixelの結果を、FIFOに積む（Texture bufferから読んだ値）。
//			: GPUを使わない。D/Z bufferの結果と、積んだ順に返る 
// Param	: 結果（RDBKの値）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::pushReadValue(u16 value)
{
	READ_ENTRY e;
	e.batch = 0;
	e.index = 0;
	e.z = false;
	e.fixed = true;
	e.value = value;
	mReadCur.push_back(e);
}
//--------------------------------------------------------------------------------------------------
// hasReadBack
// Desc		: 読み戻した結果が、返す順に残っているか 
// Param	: なし 
// Return	: 真=残っている 
//--------------------------------------------------------------------------------------------------
bool AurRasterizer::hasReadBack()
{
	return (!mReadFifo.empty());
}
//--------------------------------------------------------------------------------------------------
// pullReadBack
// Desc		: Read pixelの結果を、積んだ順に1つ取り出す。
//			: GPUの読み戻しが、まだ終わっていなければ、ここで待つ（普通は、終わっている）
// Param	: 結果の出力先（RDBKの値）
// Return	: 真=取り出した 
//			: 偽=結果がない 
//--------------------------------------------------------------------------------------------------
bool AurRasterizer::pullReadBack(u16 *value)
{
	if (mReadFifo.empty()) {
		return (false);
	}
	const READ_ENTRY e = mReadFifo.front();
	mReadFifo.pop_front();
	if (e.fixed) {
		*value = e.value;
		return (true);
	}

	READ_BATCH *b = &mBatches[e.batch - mBatchBase];
	if (!b->fetched) {
		FetchBatch(b);
	}
	const u32 r = b->results[e.index];
	*value = e.z ? (u16)(r >> 16) : (u16)(r & 0xffff);

	// 全部返したバッチは捨てる 
	b->remaining--;
	while (!mBatches.empty() && (mBatches.front().remaining == 0)) {
		mBatches.pop_front();
		mBatchBase++;
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// attachPE
// Desc		: PEを参照できるようにする。メモリコントローラがPEを参照する（Appendix A.3）
// Param	: PE 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::attachPE(IPEBus *pe)
{
	// 破棄してはならない 
	mPE = pe;
}
//--------------------------------------------------------------------------------------------------
// attachTexture
// Desc		: テクスチャバッファの読み出し口を設定する 
// Param	: テクスチャバッファ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::attachTexture(ITextureSource *t)
{
	// 破棄してはならない 
	mTexSrc = t;
}
//--------------------------------------------------------------------------------------------------
// onTextureWrite
// Desc		: テクスチャバッファのバンクが書き換わった。版数を進める 
// Param	: バンク 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::onTextureWrite(u32 bank)
{
	mTexVersion[bank & 0x1f]++;
}
//--------------------------------------------------------------------------------------------------
// TextureSlot
// Desc		: バンクのスナップショットの番号を返す。このフレームですでに取った最新のものが、
//			: いまの版数と同じなら、それを使う。違えば、バンクから取る 
// Param	: バンク 
// Return	: スナップショットの番号 
//			: AUR_TEXTURE_MISSING=バンクが実機のサイズの外（全テクセルが透明）
//			: AUR_TEXTURE_FULL=スナップショットの置き場が満杯 
// CAUTION	: バンクが実機のサイズの外のときの動作は、マニュアルに記述がない 
//--------------------------------------------------------------------------------------------------
u32 AurRasterizer::TextureSlot(u32 bank)
{
	// 保留中の書き込み（DTT）があれば、確定してから使う 
	if (mTexSrc) {
		mTexSrc->settle(bank);
	}
	if (mTexSlot[bank] >= 0 && mTexSlotVersion[bank] == mTexVersion[bank]) {
		return ((u32)mTexSlot[bank]);
	}
	const u16 *data = mTexSrc ? mTexSrc->buffer(bank) : nullptr;
	if (!data) {
		return (AUR_TEXTURE_MISSING);
	}
	s32 slot = mFrame->addTexture(data);
	if (slot < 0) {
		return (AUR_TEXTURE_FULL);
	}
	mTexSlot[bank] = slot;
	mTexSlotVersion[bank] = mTexVersion[bank];
	return ((u32)slot);
}
//--------------------------------------------------------------------------------------------------
// swap
// Desc		: バッファの切替えとクリア（メモリコントローラの仕事）。レジスタをラッチする 
// Param	: Display control register
//			: PE control register
//			: PE I-C mask register
//			: PE clear z value register
//			: PE clear color value register
//			: PE clear mask register
//			: PE frame control register
//			: 垂直のずらし（EVB - VCE表示開始ラスター）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::swap(
	u16 dpctl,
	u16 peControl,
	u16 icMask,
	u16 clearZ,
	u16 clearColor,
	u16 clearMask,
	u16 clearTexture,
	u16 cwtXOffset,
	u16 cwtYOffset,
	u16 frameControl,
	s32 shiftY)
{
	mSwapsInFrame++;

	// ビデオ出力に使うレジスタ 
	mFrameReg.dpctl = dpctl;
	mFrameReg.peControl = peControl;
	mFrameReg.icMask = icMask;
	mFrameReg.shiftY = shiftY;

	// BSLでfrontにするバッファを選び、BCM=01ならクリアする。PE_PROCESSの順序で適用される 
	u32 bsl = (frameControl & AUR_FC_BSL_MASK) >> AUR_FC_BSL_SHIFT;
	u32 bcm = dpctl & AUR_DPCTL_BCM_MASK;

	// スワップ後のクリアは、従来通りBCM（とDTT）で決まる。HCEは、Video outの動作とZ比較の動作を指定する
	// だけで、クリア動作は変えない（Appendix B 注1）。BCM=01のクリアは、色もZも行う。BCM=10（CWT）は、テクスチャのコピーでクリアする。
	// Hidden clear（HCE=1）は、PVLD（ピクセルバリッドフラグ）を操作することで、クリア動作の時間を0にする。
	// 切り替えたあとのbackのPVLDを「未描画」にし、そのバッファに描くときのZ比較と、frontになったあとの
	// Video outの読み出しで、「未描画」の画素を扱う。時間は引かない（MC）。
	// CAUTION: PVLDの2bitが何に対応するか、Video outが読むときのフラグの戻し方は、マニュアルに記述がない。
	//			内容はハードウェアが制御する（1.4.2.4）。ここでは、PVLDをbit13:12とし、DisplayとZで別々の
	//			フラグとする。PE target registerのWBENと同じ並びで、PVLD[1]=Z、PVLD[0]=Display。
	//			それぞれの書き込み（WBEN）でフラグが立つ。立つかどうかは、PE maskに従う（マスクに忠実。
	//			矛盾した設定は実機と同じく壊れる）。
	// CAUTION: 実機は、PVLDを、Video outのピクセル読み出し時に「未描画」にするはずだが、ここではスワップ時に行う。
	//			SWV=1（Vsync）のスワップなら、frontは全ラスターが読まれたあとなので、結果は同じ。
	// CAUTION: 未描画の画素のZは、Z比較のときにPE clear Z value registerの値とみなす。
	//			マニュアルには、HCEがZ比較の動作を指定する、とだけある。
	// CAUTION: 実機は、256x240モード、BSL=2、SWV=1でのみ正しく動作する（Appendix B）。
	//			WDM=1などの条件を外れたときの動作は不明。ここでは条件を見ずに同じ動作をする。
	// CAUTION: Video outがDisplay buffer[15..14]をPE clear mask / clear colorでクリアする動作（Appendix B 注3）も、
	//			PVLDと同じくスワップ時に行う。 
	bool hidden = (dpctl & AUR_DPCTL_HCE) != 0;
	bool clear = (bcm == AUR_DPCTL_BCM1);

	// BCM=10（CWT）。バンクグループの各バンクのスナップショットを取って、クリアとして積む。
	// バンクグループは、XBS（4/1/2バンク）、YBS（2/1バンク）の大きさで、TXTSELのバンクを左上として並べる。
	// 横は連続した番号、下の段は4つ先の番号（TXTSEL=3の4x2なら、3,4,5,6 / 7,8,9,10）。
	// CAUTION: バンク番号（0〜31）を越えるバンクは、存在しないものとして、テクセルを0として扱う（マニュアルに記述がない）。
	// CAUTION: XBS=11（未使用）は、4バンクとして扱う 
	AurFrameProcess::CWT cwt = {};
	bool useCwt = false;
	if (bcm == AUR_DPCTL_BCM2) {
		useCwt = true;
		const u32 xbs = (cwtXOffset >> 13) & 3;
		const u32 bw = (xbs == 1) ? 1 : (xbs == 2) ? 2 : 4;
		const u32 bh = ((cwtYOffset & (1 << 13)) != 0) ? 1 : 2;
		const u32 bank = clearTexture & 0x1f;
		for (u32 i = 0; i < 8; i++) {
			cwt.slot[i] = AUR_TEXTURE_NONE;
		}
		for (u32 cy = 0; cy < bh; cy++) {
			for (u32 cx = 0; cx < bw; cx++) {
				u32 slot = AUR_TEXTURE_NONE;
				const u32 n = bank + cy * 4 + cx;
				if (n < 32) {
					slot = TextureSlot(n);
				}
				if (slot == AUR_TEXTURE_FULL) {
					C62EMU_LOG_WARN("devices", "AurRasterizer::swap(): texture slots are full. Clear with texture was dropped.");
					mDropped++;
					useCwt = false;
					clear = false;
				}
				cwt.slot[cy * bw + cx] = slot;
			}
		}
		cwt.peControl = peControl;
		cwt.icMask = icMask;
		cwt.clearTexture = clearTexture;
		cwt.xOffset = cwtXOffset;
		cwt.yOffset = cwtYOffset;
	}
	mFrame->swap(bsl, clear, clearColor, clearMask, clearZ, hidden, useCwt ? &cwt : nullptr);
}
//--------------------------------------------------------------------------------------------------
// latchRaster
// Desc		: ラスターごとのラッチ。そのラスターで読むfrontと、描画の進み具合を記録する 
// Param	: ラスター（VCEの表示開始ラスターが0）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::latchRaster(s32 line)
{
	if ((line < 0) || (line >= AUR_VCE_VERTICAL_RESO)) {
		return;
	}
	LatchSlot(&mRaster[line], mFrame->queued());
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// InitBuffers
// Desc		: バッファの初期化 
// Param	: ID3D12Device*
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AurRasterizer::InitBuffers(ID3D12Device *dev)
{
	DescriptorContext *d = mGfxContext->descriptorContext();
	const u32 count = AUR_BUFF_W * AUR_BUFF_H;

	for (s32 i = 0; i < 2; i++) {
		ComputeBuffer *buff = new ComputeBuffer(d);
		mDBuff[i] = buff;
		
		// 初期化 
		s32 result = buff->init(
			dev,
			DXGI_FORMAT_R32_UINT,
			ComputeBuffer::VIEW_TYPE_TYPED_UAV,
			count,
			sizeof(u32),
			D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
		if (result < 0) {
			return (-1);
		}

		// クリア 
		std::vector<u32> zeros(count, 0);
		result = buff->write(
			mGfxContext->transfer(), zeros.data(), sizeof(u32) * count);
		if (result < 0) {
			return (-1);
		}
	}

	// 定数バッファ。CBVは256バイト単位 
	mCtl = new ConstantBuffer(d);
	s32 result = mCtl->init(dev, 256);
	if (result < 0) {
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// IssueReadBatch
// Desc		: いまのフレームのRead pixelの結果を、読み戻し用バッファへコピーするよう命令する（待たない）。
//			: フレームの終わり（描画が終わったあと）で呼ぶ。バッチは、1フレーム後から返し始める 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::IssueReadBatch()
{
	// GPUが結果を書くエントリの数が合わないときは捨てる 
	const u32 n = mFrame->readEntryCount();
	if (mReadGpu != n) {
		mReadCur.clear();
		mReadGpu = 0;
		return;
	}

	// GPUが結果を書くエントリがあれば、読み戻しを命令する 
	u32 number = 0;
	if (n > 0) {

		// 同じ面を使っている前のバッチが、まだ読み戻されていなければ、先に読み戻す 
		for (auto it = mBatches.begin(); it != mBatches.end(); ++it) {
			if (!it->fetched && (it->dest == mDest)) {
				FetchBatch(&(*it));
			}
		}

		if (mFrame->issueReadCopy(mDest, n) < 0) {
			C62EMU_LOG_ERROR("devices", "AurRasterizer::IssueReadBatch(): failed. Read pixel returns 0.");
		}
		mBatches.emplace_back();
		READ_BATCH &b = mBatches.back();
		b.dest = mDest;
		b.count = n;
		b.remaining = n;
		b.fetched = false;
		number = mBatchBase + (u32)mBatches.size() - 1;
		mDest ^= 1;
	}

	// いまのフレームのエントリを、積んだ順に、FIFOの後ろへ 
	for (size_t i = 0; i < mReadCur.size(); i++) {
		if (!mReadCur[i].fixed) {
			mReadCur[i].batch = number;
		}
		mReadFifo.push_back(mReadCur[i]);
	}
	mReadCur.clear();
	mReadGpu = 0;
}
//--------------------------------------------------------------------------------------------------
// FetchBatch
// Desc		: バッチの結果を、読み戻し用バッファから読む。GPUが、まだ終わっていなければ待つ 
// Param	: バッチ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::FetchBatch(READ_BATCH *b)
{
	if (!mFrame->readDone()) {
		mFrame->waitRead();
	}
	b->results.assign(b->count, 0);
	if (!mFrame->fetchReadResults(b->dest, b->count, b->results.data())) {
		C62EMU_LOG_ERROR("devices", "AurRasterizer::FetchBatch(): failed. Read pixel returns 0.");
	}
	b->fetched = true;
}
//--------------------------------------------------------------------------------------------------
// copyDisplay
// Desc		: DTT。swap()のあとに呼ぶ。新しくbackになった面（スワップ前のfront）のDisplay bufferを、
//			: 読み戻し用バッファへコピーするよう命令する。待たない 
// Param	: なし 
// Return	: チケット（0以上）。-1=失敗（2つとも使用中）
// CAUTION	: GPUがPE_PROCESSを適用するのは、dispatch()（フレームの終わり）だけ。コピーの元の面は、
//			  前のdispatch()で描き終わっている前提（前のdispatch()のあとのスワップが、このスワップだけのとき）。
//			  dispatch()の間にスワップが2回以上あると、元の面に積まれた処理が、まだ適用されていない 
//--------------------------------------------------------------------------------------------------
s32 AurRasterizer::copyDisplay()
{
	s32 ticket = !mDttUsed[0] ? 0 : !mDttUsed[1] ? 1 : -1;
	if (ticket < 0) {
		return (-1);
	}
	if (mSwapsInFrame >= 2) {
		C62EMU_LOG_WARN("devices", "AurRasterizer::copyDisplay(): there are two or more swaps in a frame. DTT copies the display buffer before the previous swap is drawn.");
	}
	if (mFrame->issueDisplayCopy((u32)ticket) < 0) {
		return (-1);
	}
	mDttUsed[ticket] = true;
	return (ticket);
}
//--------------------------------------------------------------------------------------------------
// copyDone
// Desc		: copyDisplay()したコピーが終わったか。待たない 
// Param	: チケット 
// Return	: 真=終わった 
//--------------------------------------------------------------------------------------------------
bool AurRasterizer::copyDone(s32 ticket)
{
	if ((ticket < 0) || (ticket > 1) || !mDttUsed[ticket]) {
		return (true);
	}
	return (mFrame->displayCopyDone());
}
//--------------------------------------------------------------------------------------------------
// fetchCopy
// Desc		: コピーしたDisplay bufferを読む。終わっていなければ待つ。チケットは解放される 
// Param	: チケット 
//			: 出力先（256x256個のu16）
// Return	: 真=成功 
//--------------------------------------------------------------------------------------------------
bool AurRasterizer::fetchCopy(s32 ticket, u16 *out)
{
	if ((ticket < 0) || (ticket > 1) || !mDttUsed[ticket]) {
		return (false);
	}
	if (!mFrame->displayCopyDone()) {
		mFrame->waitDisplayCopy();
	}
	bool ok = mFrame->fetchDisplayCopy((u32)ticket, out);
	mDttUsed[ticket] = false;
	return (ok);
}
//--------------------------------------------------------------------------------------------------
// TransferLines
// Desc		: 区間のラスターを、frontからVCEへ転送する 
// Param	: 区間のスロット（front、Hidden clear、clear color / mask）
//			: 先頭のラスター 
//			: 終わりのラスター（含まない）
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AurRasterizer::TransferLines(const RASTER *r, u32 first, u32 end)
{
	CONTROL ctl = {
		r->front,
		first,
		end,
		mFrameReg.peControl,
		mFrameReg.icMask,
		mFrameReg.shiftY,
		r->dpctl,
		r->clearColor,
		r->clearMask,
		{r->overlayLut[0], r->overlayLut[1], r->overlayLut[2]}
	};
	s32 result = mCtl->write(mGfxContext->transfer(), &ctl, sizeof(ctl));
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "AurRasterizer::TransferLines(): failed to transfer.");
		return (-1);
	}
	return (mCompute->dispatchSync());
}
//--------------------------------------------------------------------------------------------------
// LatchSlot
// Desc		: ラスターのスロットに、いまのfrontと、Video outが使うレジスタを記録する 
// Param	: スロット 
//			: そのラスターの時点までに積まれたPE_PROCESSの数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::LatchSlot(RASTER *r, u32 pos)
{
	r->front = mFrame->front();
	r->pos = pos;

	// Hidden clear（HCE=1）のVideo outは、そのときのPE clear color / clear maskで、未描画の画素を置き換える（Appendix B 注2）
	r->dpctl = mFrameReg.dpctl;
	r->clearColor = mPE->clearColor();
	r->clearMask = mPE->clearMask();

	// Overlay LUT。Write LUTの書き込み動作が終わったあとのラスターから有効になる 
	for (u32 i = 0; i < 3; i++) {
		r->overlayLut[i] = mPE->overlayLut(i + 1);
	}
}

//--------------------------------------------------------------------------------------------------
// SetupVertex
// Desc		: 頂点1つのチェックと、デバイス座標への変換（三角形と線分で共通）
// Param	: 出力先 
//			: 頂点 
//			: window scale register x4
//			: TE control register。SOVF=1のときは、論理領域のチェックをしない
// Return	: 真=変換した 
//			: 偽=リジェクト 
//--------------------------------------------------------------------------------------------------
bool AurRasterizer::SetupVertex(
	TRIANGLE::POINT *out,
	const IAurRasterizer::VERTEX &v,
	const s16 *st,
	u16 cr)
{
	// CAUTION	: SOVF=1のとき、論理領域の外の頂点は、折り返された位置に演算される（マニュアル）。
	//			: 折り返しは、正規スクリーン座標（1.0.15）とデバイス座標（1.15.0）のそれぞれの16bitで行うと解釈した。
	//			: マニュアルに桁数の記述はない。また、座標変換が少し速くなる分の時間は入れていない 

	const bool skipOverflow = ((cr & AUR_CR_SOVF) != 0);
	s32 xs = v.x;
	s32 ys = v.y;
	s32 zs = v.z;

	// リジェクト1
	{
		// 透視投影の W が 0 以下（ビュー座標系のZがfより大きい）。
		// 割り算ができないため、その頂点を含むプリミティブはリジェクトされる。
		// TEはこのとき 1/W = 0 を渡す
		if (v.rw <= 0) {
			return (false);
		}

		// 正規スクリーン座標系の論理領域外。SOVF=1のときは、リジェクトせず、16bitに折り返す 
		if (skipOverflow) {
			xs = (s16)v.x;
			ys = (s16)v.y;
			zs = (s16)v.z;
		}
		else if ((v.x < AUR_NSC_MIN_XY) || (v.x >= AUR_NSC_MAX_XY) ||
			(v.y < AUR_NSC_MIN_XY) || (v.y >= AUR_NSC_MAX_XY) ||
			(v.z < AUR_NSC_MIN_Z)  || (v.z > AUR_NSC_MAX_Z)) {
			return (false);
		}
	}

	// 正規スクリーン座標からデバイス座標へ変換 
	{
		//   xd = scx * xs + trx
		//   yd = scy * ys + try
		//   zd = 65536 * zs + 65535
		// scx, trx, scy, try は 1.15.0（符号付き整数）。xs, ys, zs は小数(1.0.15)なので、
		// 積を15bit算術右シフトして整数にする。
		// 積はs32を超えるため、ScaleFrac()で整数部と小数部に分けて計算する（結果は同じ）。
		// 透視除算(1/Wを掛ける)はTEのtransformVertexで済んでいる。ここでは行わない
		out->dx = ScaleFrac(st[0], xs) + st[1];
		out->dy = ScaleFrac(st[2], ys) + st[3];
		out->z = 2 * zs + 65535;
		out->c = v.C;
		out->light = v.I;
		out->rw = v.rw;
		out->uv = ((u32)v.u & 0xff) | (((u32)v.v & 0xff) << 8);
	}

	// リジェクト2: デバイス座標系の論理領域外。SOVF=1のときは、リジェクトせず、16bitに折り返す 
	if (skipOverflow) {
		out->dx = (s16)out->dx;
		out->dy = (s16)out->dy;
	}
	else if ((out->dx < AUR_DEV_MIN) || (out->dx >= AUR_DEV_MAX) ||
		(out->dy < AUR_DEV_MIN) || (out->dy >= AUR_DEV_MAX)) {
		return (false);
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// SetupLine
// Desc		: 線分のセットアップ。端点は頂点0、1。頂点2には頂点1を入れる（色のCと、Iの補間は、
//			: 三角形と同じ処理を使うため）
// Param	: 出力先 
//			: 頂点リスト（2つ）
//			: window clip register x4
//			: window scale register x4
//			: TE control register
// Return	: 真=セットアップ 
//			: 偽=リジェクト、またはクリップ矩形の外 
//--------------------------------------------------------------------------------------------------
bool AurRasterizer::SetupLine(
	TRIANGLE *out,
	const IAurRasterizer::VERTEX v[2],
	const s16 *clip,
	const s16 *st,
	u16 cr)
{
	// CAUTION	: 画素数の見積もりは、クリップ後のbboxの、長い軸の画素数。実機の値は不明 
	
	out->area = 0;
	out->pixels = 0;

	// チェック、座標変換 
	for (s32 i = 0; i < 2; i++) {
		if (!SetupVertex(&out->p[i], v[i], st, cr)) {
			return (false);
		}
	}
	out->p[2] = out->p[1];

	// XYクリップ：bboxをクリップ矩形で絞る 
	s32 left	= clip[0] & 0x1ff;
	s32 top		= clip[1] & 0xff;
	s32 right	= clip[2] & 0x1ff;
	s32 bottom	= clip[3] & 0xff;
	s32 minX = (out->p[0].dx < out->p[1].dx) ? out->p[0].dx : out->p[1].dx;
	s32 maxX = (out->p[0].dx < out->p[1].dx) ? out->p[1].dx : out->p[0].dx;
	s32 minY = (out->p[0].dy < out->p[1].dy) ? out->p[0].dy : out->p[1].dy;
	s32 maxY = (out->p[0].dy < out->p[1].dy) ? out->p[1].dy : out->p[0].dy;
	const s32 absDx = maxX - minX;
	const s32 absDy = maxY - minY;
	if (minX < left) {
		minX = left;
	}
	if (minY < top) {
		minY = top;
	}
	if (maxX > right) {
		maxX = right;
	}
	if (maxY > bottom) {
		maxY = bottom;
	}
	if ((minX > maxX) || (minY > maxY)) {
		return (false);
	}
	out->minX = minX;
	out->maxX = maxX;
	out->minY = minY;
	out->maxY = maxY;

	// 画素数の見積もり。長い軸（同じ長さならX）のクリップ後の画素数 
	out->pixels = (u32)((absDx >= absDy) ? (maxX - minX + 1) : (maxY - minY + 1));
	return (true);
}
//--------------------------------------------------------------------------------------------------
// SetupTriangle
// Desc		: セットアップ 
// Param	: 出力先 
//			: 頂点リスト 
//			: window clip register x4
//			: window scale register x4
//			: TE control register
// Return	: 真=セットアップ 
//			: 偽=リジェクト 
//--------------------------------------------------------------------------------------------------
bool AurRasterizer::SetupTriangle(
	TRIANGLE *out,
	const IAurRasterizer::VERTEX v[3],
	const s16 *clip,
	const s16 *st,
	u16 cr)
{
	out->area = 0;
	out->pixels = 0;

	// window clip register
	s32 left	= clip[0] & 0x1ff;
	s32 top		= clip[1] & 0xff;
	s32 right	= clip[2] & 0x1ff;
	s32 bottom	= clip[3] & 0xff;
	//printf("clip: l=%d,t=%d,r=%d,b=%d\n", left, top, right, bottom);

	// チェック、座標変換 
	for (s32 i = 0; i < 3; i++) {
		if (!SetupVertex(&out->p[i], v[i], st, cr)) {
			return (false);
		}
	}

	// 外積。符号が向き、絶対値の半分が面積。
	// デバイス座標は、リジェクトされなければ-4088以上4096未満で、積の差は2^27に収まる。
	// SOVF=1では16bitに折り返した値なので、積の差が32bitを超えうる。64bitで求める
	s64 cross = (s64)(out->p[1].dx - out->p[0].dx) * (out->p[2].dy - out->p[0].dy)
			  - (s64)(out->p[2].dx - out->p[0].dx) * (out->p[1].dy - out->p[0].dy);
	// 面積0。塗る画素がないので、通常は捨てる。
	// ただし、頂点が重なっていてRJM=1のときは捨てない（シェーダーに渡す）。
	// RJM=1で2頂点が重なった三角形は直線、3頂点が重なれば点として描かれ、
	// ZとIは第1頂点の値になる（マニュアル 注3）。ここでは捨てないことだけを行い、
	// 直線や点の描画はシェーダー側の仕事とする。
	// CAUTION: 重なりの判定はデバイス座標で行っているが、
	//			マニュアルの「スクリーン座標系」がどちらかは未確認 
	bool degenerate = (cross == 0);
	if (degenerate) {
		bool overlap =
			((out->p[0].dx == out->p[1].dx) && (out->p[0].dy == out->p[1].dy)) ||
			((out->p[1].dx == out->p[2].dx) && (out->p[1].dy == out->p[2].dy)) ||
			((out->p[0].dx == out->p[2].dx) && (out->p[0].dy == out->p[2].dy));
		if (!(overlap && (cr & AUR_CR_RJM))) {
			return (false);
		}
	}

	// バックフェイスカル 
	// 向きを持たない（面積0）三角形は対象外とする。
	// CAUTION: 面積0にBCEが効くかはマニュアルに記述がない 
	if (!degenerate && (cr & AUR_CR_BCE) && ((cross < 0) == (AUR_BACKFACE_CROSS_SIGN < 0))) {
		return (false);
	}

	// エリア 
	u64 absCross = (u64)((cross < 0) ? -cross : cross);
	u64 half = (absCross + 1) / 2;
	u32 area = (half > 0xffffffffull) ? 0xffffffffu : (u32)half;
	out->area = area;
 
	// XYクリップ：bboxをクリップ矩形で絞る 
	s32 minX = out->p[0].dx, maxX = out->p[0].dx;
	s32 minY = out->p[0].dy, maxY = out->p[0].dy;
	for (s32 i = 1; i < 3; i++) {
		if (out->p[i].dx < minX) {
			minX = out->p[i].dx;
		}
		if (out->p[i].dx > maxX) {
			maxX = out->p[i].dx;
		}
		if (out->p[i].dy < minY) {
			minY = out->p[i].dy;
		}
		if (out->p[i].dy > maxY) {
			maxY = out->p[i].dy;
		}
	}
	if (minX < left) {
		minX = left;
	}
	if (minY < top) {
		minY = top;
	}
	if (maxX > right) {
		maxX = right;
	}
	if (maxY > bottom) {
		maxY = bottom;
	}

	// 全部クリップ矩形の外。頂点は論理領域内なのでリジェクトではなくクリップ 
	if ((minX > maxX) || (minY > maxY)) {
		return (false);	
	}

	// bbox
	out->minX = minX;
	out->maxX = maxX;
	out->minY = minY;
	out->maxY = maxY;
 
	// 画素数の見積もり。面積と、クリップ後のbbox面積の小さい方。
	// Zクリップ(zdが0..65535の外)で落ちる画素は見積もりに含めない。
	// クリップ矩形は最大512x256なのでu32に収まる
	u32 w = (u32)(maxX - minX + 1);
	u32 h = (u32)(maxY - minY + 1);
	u32 bbox = w * h;
	if (degenerate) {
		// 面積0。描かれるとすれば線か点なので、長い方の辺の画素数とする。
		// CAUTION: 実機の画素数は不明。見積もり 
		out->pixels = (w > h) ? w : h;
	}
	else {
		out->pixels = (area < bbox) ? area : bbox;
	}

	// 描画対象 
	return (true);	
}

//--------------------------------------------------------------------------------------------------
// ラスタライザ本体（ビデオ出力）
//--------------------------------------------------------------------------------------------------
// Rasterizer
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
//			: オーナー 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AurRasterizer::Rasterizer::Rasterizer(
	GraphicsContext *gfxContext,
	AurRasterizer *owner)
	: VideoTransfer(gfxContext)
{
	// 破棄してはならない 
	mOwner = owner;
}
//--------------------------------------------------------------------------------------------------
// ~Rasterizer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AurRasterizer::Rasterizer::~Rasterizer()
{
}
//--------------------------------------------------------------------------------------------------
// protected
//--------------------------------------------------------------------------------------------------
// BuildTables
// Desc		: RootSignatureに追加バッファを登録するコールバック 
// Param	: 登録先ルートシグネチャ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::Rasterizer::BuildTables(RootSignature *rootSig)
{
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_CBV, 0, 1, 0);	// b0 Control 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 0, 1, 0);	// u0 FrameBuff 0
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 1, 0);	// u1 FrameBuff 1
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 2, 1, 0);	// u2 DBuf（書き込み側）
}
//--------------------------------------------------------------------------------------------------
// BindResources
// Desc		: 追加バッファをコマンドリストに追加するコールバック 
// Param	: ID3D12GraphicsCommandList*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::Rasterizer::BindResources(ID3D12GraphicsCommandList *list)
{
	list->SetComputeRootDescriptorTable(0, mOwner->control()->handleGpu());
	list->SetComputeRootDescriptorTable(1, mOwner->framebuff0()->handleGpu());
	list->SetComputeRootDescriptorTable(2, mOwner->framebuff1()->handleGpu());
	list->SetComputeRootDescriptorTable(3, mOwner->dbuffBack()->handleGpu());
}
//--------------------------------------------------------------------------------------------------
// BarrierResources
// Desc		: リソースバリアコマンド発行 
// Param	: CommandContext*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::Rasterizer::BarrierResources(CommandContext *cmd)
{
	cmd->resourceBarrier(mOwner->dbuffBack()->get()->resource());
}


//--------------------------------------------------------------------------------------------------
// アクセス関数 
//--------------------------------------------------------------------------------------------------
// CreateAurRasterizer
// Desc		: この関数で生成する 
// Param	: D3D12Graphicsへのポインタ 
// Return	: 生成後のポインタ 
//--------------------------------------------------------------------------------------------------
AurRasterizer *CreateAurRasterizer(D3D12Graphics *gfx)
{
	AurRasterizer *rasterizer = new AurRasterizer(gfx->gfxContext());
	s32 result = rasterizer->init(gfx->dev());
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "CreatetAurRasterizer is failed");
		delete rasterizer;
		return (nullptr);
	}
	return (rasterizer);
}
//--------------------------------------------------------------------------------------------------
// AsIRasterizer
// Desc		: IRasterizerにキャストして返す 
// Param	: AurRasterizerのポインタ 
// Return	: IRasterizer*
//--------------------------------------------------------------------------------------------------
IRasterizer *AsIRasterizer(AurRasterizer *rasterizer)
{
	return (static_cast<IRasterizer*>(rasterizer));
}

}	// c62emu

