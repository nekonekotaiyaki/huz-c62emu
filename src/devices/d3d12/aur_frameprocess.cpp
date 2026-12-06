//--------------------------------------------------------------------------------------------------
// File		: aur_frameprocess.cpp
// Desc		: Aurora フレームプロセス シェーダーグルー 
//--------------------------------------------------------------------------------------------------
#include "aur_frameprocess.h"
#include "common/logger.h"
#include "devices/d3d12/shader/devices_shader_generated.h"
#include <vector>
#include <algorithm>

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// AurFrameProcess
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AurFrameProcess::AurFrameProcess(GraphicsContext *gfxContext)
{
	mGfxContext = gfxContext;	// 破棄してはならない 
	mCompute = nullptr;
	mFrameBuff[0] = nullptr;
	mFrameBuff[1] = nullptr;
	mZBuff = nullptr;
	mProcessBuff = nullptr;
	mImageBuff = nullptr;
	mTextureBuff = nullptr;
	mSpriteBuff = nullptr;
	mProbeBuff[0] = nullptr;
	mProbeBuff[1] = nullptr;
	mProbeZ = nullptr;
	mCdBuff = nullptr;
	mProbeValid = false;
	mProbeDone = 0;
	mReadBuff = nullptr;
	mPixStart = nullptr;
	mPixList = nullptr;
	mReadback[0] = nullptr;
	mReadback[1] = nullptr;
	mDttReadback[0] = nullptr;
	mDttReadback[1] = nullptr;
	mDttCopy = false;
	mDttSrc = 0;
	mDttDest = 0;
	mDttInFlight = false;
	mCopyBytes = 0;
	mCopyDest = 0;
	mReadInFlight = false;
	mCtl = nullptr;
	mFrameBack = 0;
}
//--------------------------------------------------------------------------------------------------
// ~AurFrameProcess
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AurFrameProcess::~AurFrameProcess()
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
s32 AurFrameProcess::init(ID3D12Device *dev)
{
	s32 result = InitBuffers(dev);
	if (result < 0) {
		return (-1);
	}

	// 1グループ=1ラスタ（256スレッド）。物理256x256画素 
	VideoTransfer::INIT_PARAM initParam = {1, AUR_BUFF_H, 1};
	Processor *processor = new Processor(mGfxContext, this);
	result = processor->init(dev, gAurFrameProcessCsh, gAurFrameProcessCshSize, &initParam);
	if (result < 0) {
		delete processor;
		C62EMU_LOG_ERROR("devices", "AurFrameProcess: failed to initialize Processor.");
		return (-1);
	}
	mCompute = processor;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 終了処理 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 AurFrameProcess::shutdown()
{
	if (mCompute) {
		delete mCompute;
		mCompute = nullptr;
	}
	if (mCtl) {
		delete mCtl;
		mCtl = nullptr;
	}
	if (mProcessBuff) {
		delete mProcessBuff;
		mProcessBuff = nullptr;
	}
	if (mTextureBuff) {
		delete mTextureBuff;
		mTextureBuff = nullptr;
	}
	if (mImageBuff) {
		delete mImageBuff;
		mImageBuff = nullptr;
	}
	if (mSpriteBuff) {
		delete mSpriteBuff;
		mSpriteBuff = nullptr;
	}
	for (s32 i = 0; i < 2; i++) {
		if (mReadback[i]) {
			mReadback[i]->Release();
			mReadback[i] = nullptr;
		}
		if (mDttReadback[i]) {
			mDttReadback[i]->Release();
			mDttReadback[i] = nullptr;
		}
	}
	if (mPixList) {
		delete mPixList;
		mPixList = nullptr;
	}
	if (mPixStart) {
		delete mPixStart;
		mPixStart = nullptr;
	}
	if (mReadBuff) {
		delete mReadBuff;
		mReadBuff = nullptr;
	}
	if (mZBuff) {
		delete mZBuff;
		mZBuff = nullptr;
	}
	if (mProbeZ) {
		delete mProbeZ;
		mProbeZ = nullptr;
	}
	if (mCdBuff) {
		delete mCdBuff;
		mCdBuff = nullptr;
	}
	for (s32 i = 0; i < 2; i++) {
		if (mProbeBuff[i]) {
			delete mProbeBuff[i];
			mProbeBuff[i] = nullptr;
		}
		if (mFrameBuff[i]) {
			delete mFrameBuff[i];
			mFrameBuff[i] = nullptr;
		}
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// pushTriangle
// Desc		: 三角形の処理を積む。描き込み先は、いまのbackになる 
// Param	: セットアップ済みの三角形 
//			: PE mask register（Display bufferへの書き込みマスク）
//			: PE target register（WBEN：Display / Z bufferの書き込み許可）
//			: PE control register（ZCAT：Z比較を常に真にする）
//			: PE clear Z value register（Hidden clearの、未描画の画素とのZ比較に使う）
//			: Display control register（HCE：Hidden clear）
//			: PE I-C mask register（色のIとCの境界）
//			: TE control register（ICM：I-Cカラーモード、MSH：メッシュ禁止）
//			: TE mesh pattern register
//			: PE flash IC value register
//			: テクスチャのスナップショットの番号（AUR_TEXTURE_NONE/MISSINGもある）
// Return	: 真=積んだ 
//			: 偽=キューが満杯で捨てた 
//--------------------------------------------------------------------------------------------------
bool AurFrameProcess::pushTriangle(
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
	u32 texture)
{
	return (PushPrimitive(
		PE_PROCESS_TRIANGLE, tri, peMask, peTarget, peControl, peClearZ,
		dpctl, icMask, teControl, meshPattern, flashIc, texture));
}
//--------------------------------------------------------------------------------------------------
// pushLine
// Desc		: 線分を積む。引数と動作は、pushTriangleと同じ（テクスチャはない）。
//			: triのp[0]とp[1]が端点。p[2]にはp[1]が入っている 
// Return	: 真=積んだ 
//			: 偽=キューが満杯で捨てた 
//--------------------------------------------------------------------------------------------------
bool AurFrameProcess::pushLine(
	const TRIANGLE *tri,
	u16 peMask,
	u16 peTarget,
	u16 peControl,
	u16 peClearZ,
	u16 dpctl,
	u16 icMask,
	u16 teControl,
	u16 meshPattern,
	u16 flashIc)
{
	return (PushPrimitive(
		PE_PROCESS_LINE, tri, peMask, peTarget, peControl, peClearZ,
		dpctl, icMask, teControl, meshPattern, flashIc, AUR_TEXTURE_NONE));
}
//--------------------------------------------------------------------------------------------------
// PushPrimitive
// Desc		: 三角形、線分を積む 
// Param	: PE_PROCESS_TRIANGLE / PE_PROCESS_LINE 
//			: pushTriangleと同じ 
// Return	: 真=積んだ 
//			: 偽=キューが満杯で捨てた 
//--------------------------------------------------------------------------------------------------
bool AurFrameProcess::PushPrimitive(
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
	u32 texture)
{
	// クリアのために、少し空けておく 
	if (mQueue.size() >= (AUR_QUEUE_MAX - AUR_QUEUE_RESERVE)) {
		return (false);
	}

	PE_PROCESS process = {};
	process.kind = kind;
	process.buffer = mFrameBack;
	process.mask = peMask;
	process.peTarget = peTarget;
	process.peControl = peControl;
	process.dpctl = dpctl;
	process.icMask = icMask;
	process.teControl = teControl;
	process.meshPattern = meshPattern;
	process.flashIc = flashIc;
	process.clearZ = peClearZ;
	process.texSlot = texture;
	process.tri = *tri;
	mQueue.push_back(process);
	return (true);
}
//--------------------------------------------------------------------------------------------------
// addTexture
// Desc		: テクスチャのスナップショットを追加する。2テクセルを1ワードに詰める（下位が偶数番） 
// Param	: バンクの先頭（256x256テクセル）
// Return	: スナップショットの番号。置き場が満杯なら-1 
//--------------------------------------------------------------------------------------------------
s32 AurFrameProcess::addTexture(const u16 *bank)
{
	const u32 count = (u32)(mTextureData.size() / AUR_TEXTURE_WORDS);
	if (count >= AUR_TEXTURE_SLOTS) {
		return (-1);
	}
	mTextureData.resize(mTextureData.size() + AUR_TEXTURE_WORDS);
	u32 *dst = &mTextureData[(size_t)count * AUR_TEXTURE_WORDS];
	for (u32 i = 0; i < AUR_TEXTURE_WORDS; i++) {
		dst[i] = (u32)(bank[i * 2] & 0x1ff) | ((u32)(bank[i * 2 + 1] & 0x1ff) << 16);
	}
	return ((s32)count);
}
//--------------------------------------------------------------------------------------------------
// pushFillBuffer
// Desc		: Fill bufferを積む。描き込み先は、いまのbackになる 
// Param	: left, top, right, bottom（論理座標）
//			: Display bufferの値 
//			: Z bufferの値 
//			: PE mask register（Display bufferへの書き込みマスク）
//			: PE target register（WBEN：Display / Z bufferの書き込み許可）
// Return	: 真=積んだ 
//			: 偽=キューが満杯で捨てた 
//--------------------------------------------------------------------------------------------------
bool AurFrameProcess::pushFillBuffer(
	u16 left, u16 top, u16 right, u16 bottom, u16 d, u16 z, u16 peMask, u16 peTarget)
{
	if (mQueue.size() >= (AUR_QUEUE_MAX - AUR_QUEUE_RESERVE)) {
		return (false);
	}
	PE_PROCESS process = {};
	process.kind = PE_PROCESS_FILL;
	process.buffer = mFrameBack;
	process.mask = peMask;
	process.peTarget = peTarget;
	process.left = left;
	process.top = top;
	process.right = right;
	process.bottom = bottom;
	process.clearColor = d;
	process.clearZ = z;
	mQueue.push_back(process);
	return (true);
}
//--------------------------------------------------------------------------------------------------
// pushPutImage
// Desc		: Put imageを積む。描き込み先は、いまのbackになる 
// Param	: left, top, right, bottom（論理座標）
//			: イメージ（withZ=falseは[d]の並び、withZ=trueは[d,z]の並び）
//			: イメージのワード数 
//			: 真=Z付き 
//			: default Z（withZ=falseのとき）
//			: PE target register（WBEN：Display / Z bufferの書き込み許可）
// Return	: 真=積んだ 
//			: 偽=キューかイメージバッファが満杯で捨てた 
//--------------------------------------------------------------------------------------------------
bool AurFrameProcess::pushPutImage(
	u16 left, u16 top, u16 right, u16 bottom,
	const u16 *data, u32 words, bool withZ, u16 defaultZ, u16 peTarget)
{
	if (mQueue.size() >= (AUR_QUEUE_MAX - AUR_QUEUE_RESERVE)) {
		return (false);
	}
	if ((mImageData.size() + words) > AUR_IMAGE_MAX) {
		return (false);
	}
	PE_PROCESS process = {};
	process.kind = PE_PROCESS_PUT;
	process.buffer = mFrameBack;
	process.peTarget = peTarget;
	process.left = left;
	process.top = top;
	process.right = right;
	process.bottom = bottom;
	process.clearZ = defaultZ;
	process.imageOffset = (u32)mImageData.size();
	process.imageCount = words;
	process.imageMode = withZ ? 1 : 0;
	for (u32 i = 0; i < words; i++) {
		mImageData.push_back(data[i]);
	}
	mQueue.push_back(process);
	return (true);
}
//--------------------------------------------------------------------------------------------------
// pushSprites
// Desc		: スプライトの起動1回分を積む。描き込み先は、いまのbackになる。
//			: SpriteDataバッファには、レコードを並べ、そのあとに行パラメータを置く 
// Param	: レコード（AUR_SPRITE_WORDSワード x 個数。[8]は行番号）
//			: 個数 
//			: Fnc 4の行パラメータ（2ワード/行）、行数 
//			: Sprite window clip（論理座標。両端を含む）left, top, right, bottom 
//			: PE control register（C12M）
//			: PE I-C mask register
//			: Display control register（HCE）
//			: PE clear Z value register（Hidden clear中のZ比較）
// Return	: 真=積んだ 
//			: 偽=キューかスプライトのバッファが満杯で捨てた 
//--------------------------------------------------------------------------------------------------
bool AurFrameProcess::pushSprites(
	const u32 *records, u32 count, const u32 *rows, u32 rowCount,
	u16 left, u16 top, u16 right, u16 bottom,
	u16 peControl, u16 icMask, u16 dpctl, u16 clearZ)
{
	if (count == 0) {
		return (true);
	}
	if (mQueue.size() >= (AUR_QUEUE_MAX - AUR_QUEUE_RESERVE)) {
		return (false);
	}
	const u32 recWords = count * AUR_SPRITE_WORDS;
	const u32 total = recWords + rowCount * 2;
	if ((mSpriteData.size() + total) > AUR_SPRITE_DATA_MAX) {
		return (false);
	}
	const u32 start = (u32)mSpriteData.size();
	PE_PROCESS process = {};
	process.kind = PE_PROCESS_SPRITE;
	process.buffer = mFrameBack;
	process.peControl = peControl;
	process.dpctl = dpctl;
	process.icMask = icMask;
	process.clearZ = clearZ;
	process.left = left;
	process.top = top;
	process.right = right;
	process.bottom = bottom;
	process.imageOffset = start;
	process.imageCount = count;
	for (u32 i = 0; i < recWords; i++) {
		mSpriteData.push_back(records[i]);
	}

	// 行パラメータは、レコードのあとに置く。レコードの[8]を、バッファ内の位置に直す 
	const u32 rowBase = start + recWords;
	for (u32 i = 0; i < count; i++) {
		mSpriteData[start + i * AUR_SPRITE_WORDS + 8] = rowBase + records[i * AUR_SPRITE_WORDS + 8] * 2;
	}
	for (u32 i = 0; i < rowCount * 2; i++) {
		mSpriteData.push_back(rows[i]);
	}
	mQueue.push_back(process);
	return (true);
}
//--------------------------------------------------------------------------------------------------
// pushReadPixel
// Desc		: Read pixelを積む。読む先は、いまのbackのバッファ。
//			: 直前に積んだ処理が、同じbackのRead pixelなら、1つの処理にまとめる 
// Param	: 物理画素の位置（範囲外はAUR_READ_INVALID）
// Return	: 真=積んだ 
//			: 偽=キューかエントリが満杯で捨てた 
//--------------------------------------------------------------------------------------------------
bool AurFrameProcess::pushReadPixel(u32 pos)
{
	if (mReadEntries.size() >= AUR_READ_MAX) {
		return (false);
	}
	if (!mQueue.empty() &&
		(mQueue.back().kind == PE_PROCESS_READ) && (mQueue.back().buffer == mFrameBack)) {
		mQueue.back().imageCount++;
	}
	else {
		if (mQueue.size() >= (AUR_QUEUE_MAX - AUR_QUEUE_RESERVE)) {
			return (false);
		}
		PE_PROCESS process = {};
		process.kind = PE_PROCESS_READ;
		process.buffer = mFrameBack;
		process.imageOffset = (u32)mReadEntries.size();		// 先頭のエントリ 
		process.imageCount = 1;
		mQueue.push_back(process);
	}
	mReadEntries.push_back(pos);
	return (true);
}
//--------------------------------------------------------------------------------------------------
// issueReadCopy
// Desc		: Read pixelのエントリの結果を、読み戻し用バッファへコピーする。
//			: 描画は済んでいる前提（count=0のdispatch()に、コピーを載せる）。待たない 
// Param	: コピー先の面 
//			: エントリの数 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AurFrameProcess::issueReadCopy(u32 destIndex, u32 entryCount)
{
	CONTROL ctl = {0, 0, 0, 0};
	s32 result = mCtl->write(mGfxContext->transfer(), &ctl, sizeof(ctl));
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "AurFrameProcess::issueReadCopy(): failed to transfer.");
		return (-1);
	}

	// BarrierResources()が、コピーを載せる 
	mCopyDest = destIndex;
	mCopyBytes = entryCount * sizeof(u32) * 2;
	result = mCompute->dispatch();
	mCopyBytes = 0;
	if (result < 0) {
		return (-1);
	}
	if (mCompute->signal() < 0) {
		return (-1);
	}
	mReadInFlight = true;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// issueDisplayCopy
// Desc		: いまのbackのDisplay bufferを、DTT用の読み戻しバッファへコピーする。
//			: count=0のdispatch()に、コピーを載せる。積んだPE_PROCESSは適用しない。待たない。
//			: backは、スワップで切り替わったあとの面（スワップ前のfront）。dispatch()はフレームの終わりに
//			: まとめて行うので、スワップの時点では、この面に積まれた処理は、まだ適用されていない 
// Param	: コピー先の面 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AurFrameProcess::issueDisplayCopy(u32 destIndex)
{
	CONTROL ctl = {0, 0, 0, 0};
	s32 result = mCtl->write(mGfxContext->transfer(), &ctl, sizeof(ctl));
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "AurFrameProcess::issueDisplayCopy(): failed to transfer.");
		return (-1);
	}

	// BarrierResources()が、コピーを載せる 
	mDttCopy = true;
	mDttSrc = mFrameBack;
	mDttDest = destIndex;
	result = mCompute->dispatch();
	mDttCopy = false;
	if (result < 0) {
		return (-1);
	}
	if (mCompute->signal() < 0) {
		return (-1);
	}
	mDttInFlight = true;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// displayCopyDone
// Desc		: issueDisplayCopy()した処理が終わったか。待たない 
// Param	: なし 
// Return	: 真=終わった（または、issueDisplayCopy()していない）
//--------------------------------------------------------------------------------------------------
bool AurFrameProcess::displayCopyDone()
{
	if (!mDttInFlight) {
		return (true);
	}
	if (!mCompute->isDone()) {
		return (false);
	}
	mDttInFlight = false;
	return (true);
}
//--------------------------------------------------------------------------------------------------
// waitDisplayCopy
// Desc		: issueDisplayCopy()した処理の終わりを待つ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurFrameProcess::waitDisplayCopy()
{
	if (!mDttInFlight) {
		return;
	}
	mCompute->sync();
	mDttInFlight = false;
}
//--------------------------------------------------------------------------------------------------
// fetchDisplayCopy
// Desc		: コピーされたDisplay bufferを読む。displayCopyDone()が真になってから呼ぶ 
// Param	: コピー先の面 
//			: 出力先（物理の並びのまま。画素の下位16bit。AUR_PIXELS個）
// Return	: 真=成功 
//--------------------------------------------------------------------------------------------------
bool AurFrameProcess::fetchDisplayCopy(u32 destIndex, u16 *out)
{
	D3D12_RANGE range = {0, sizeof(u32) * AUR_PIXELS};
	u32 *mapped = nullptr;
	HRESULT hr = mDttReadback[destIndex]->Map(0, &range, (void**)&mapped);
	if (FAILED(hr)) {
		C62EMU_LOG_ERROR("devices", "AurFrameProcess::fetchDisplayCopy(): failed to map.: 0x%x", hr);
		return (false);
	}
	for (u32 i = 0; i < AUR_PIXELS; i++) {
		out[i] = (u16)(mapped[i] & 0xffff);
	}
	D3D12_RANGE written = {0, 0};
	mDttReadback[destIndex]->Unmap(0, &written);
	return (true);
}
//--------------------------------------------------------------------------------------------------
// readDone
// Desc		: issueReadCopy()した処理が終わったか。待たない 
// Param	: なし 
// Return	: 真=終わった（または、issueReadCopy()していない）
//--------------------------------------------------------------------------------------------------
bool AurFrameProcess::readDone()
{
	if (!mReadInFlight) {
		return (true);
	}
	if (!mCompute->isDone()) {
		return (false);
	}
	mReadInFlight = false;
	return (true);
}
//--------------------------------------------------------------------------------------------------
// waitRead
// Desc		: issueReadCopy()した処理の終わりを待つ。普通は、すでに終わっている 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurFrameProcess::waitRead()
{
	if (!mReadInFlight) {
		return;
	}
	mCompute->sync();
	mReadInFlight = false;
}
//--------------------------------------------------------------------------------------------------
// fetchReadResults
// Desc		: コピーされた結果を読む。readDone()が真になってから呼ぶ 
// Param	: コピー先の面 
//			: エントリの数 
//			: 出力先（エントリごとの結果。D | Z<<16）
// Return	: 真=成功 
//--------------------------------------------------------------------------------------------------
bool AurFrameProcess::fetchReadResults(u32 destIndex, u32 entryCount, u32 *out)
{
	D3D12_RANGE range = {0, sizeof(u32) * 2 * entryCount};
	u32 *mapped = nullptr;
	HRESULT hr = mReadback[destIndex]->Map(0, &range, (void**)&mapped);
	if (FAILED(hr)) {
		C62EMU_LOG_ERROR("devices", "AurFrameProcess::fetchReadResults(): failed to map.: 0x%x", hr);
		return (false);
	}
	for (u32 i = 0; i < entryCount; i++) {
		out[i] = mapped[i * 2 + 1];
	}
	D3D12_RANGE written = {0, 0};
	mReadback[destIndex]->Unmap(0, &written);
	return (true);
}
//--------------------------------------------------------------------------------------------------
// swap
// Desc		: バッファの切替えとクリア。メモリコントローラの仕事 
// Param	: BSL（Buffer select）
//			: 真=切り替えたあとのbackをクリアする 
//			: PE clear color value register（16bit。上位4bitを含む）
//			: PE clear mask register（1のビットだけクリアされる）
//			: クリアZ 
//			: 真=Hidden clear（切り替えたあとのbackのPVLDを「未描画」にする）
//			: CWT（BCM=10）の指定。なければnullptr 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurFrameProcess::swap(
	u32 bsl, bool clear, u16 clearColor, u16 clearMask, u16 clearZ, bool hidden, const CWT *cwt)
{
	// frontがBuffer 0ならbackはBuffer 1（mFrameBack=1）
	// CAUTION: BSL=11（切替えなし）のときクリアが走るかは、マニュアルに記述がない。ここでは走らせる 
	switch (bsl) {
	case AUR_FC_BSL_BUFFER0:
		mFrameBack = 1;
		break;
	case AUR_FC_BSL_BUFFER1:
		mFrameBack = 0;
		break;
	case AUR_FC_BSL_SWAP:
		mFrameBack ^= 1;
		break;
	}

	// 通常のクリア。切り替えたあとのbackへ。処理として積み、いままでの三角形のあとに適用する。
	// clear maskが1のビットだけが、clear colorで塗りつぶされる。0のビットは前の値が残る（3.6.9.11）。
	// Display bufferだけにマスクが効く。Z bufferは、clearZで全ビットがクリアされる 
	// BCM=10（CWT）は、clearの代わりに、テクスチャからコピーしてクリアする。
	// Display bufferの上位4bitはclear colorから、Z bufferはclear Zで埋める 
	if (cwt) {
		if (mQueue.size() < AUR_QUEUE_MAX) {
			PE_PROCESS process = {};
			process.kind = PE_PROCESS_CLEAR_TEXTURE;
			process.buffer = mFrameBack;
			process.mask = clearMask;
			process.clearColor = clearColor;
			process.clearZ = clearZ;
			process.peControl = cwt->peControl;
			process.icMask = cwt->icMask;
			process.imageMode = cwt->clearTexture;
			process.imageOffset = cwt->xOffset;
			process.imageCount = cwt->yOffset;
			for (u32 i = 0; i < 8; i++) {
				process.cwtSlot[i] = cwt->slot[i];
			}
			mQueue.push_back(process);
		}
		else {
			C62EMU_LOG_WARN("devices", "AurFrameProcess::swap(): PE process queue is full. Clear with texture was dropped.");
		}
	}
	else if (clear) {
		if (mQueue.size() < AUR_QUEUE_MAX) {
			PE_PROCESS process = {};
			process.kind = PE_PROCESS_CLEAR;
			process.buffer = mFrameBack;
			process.mask = clearMask;
			process.clearColor = clearColor;
			process.clearZ = clearZ;
			mQueue.push_back(process);
		}
		else {
			C62EMU_LOG_WARN("devices", "AurFrameProcess::swap(): PE process queue is full. Clear was dropped.");
		}
	}

	// Hidden clear。画素の色は消さず、PVLDを「未描画」にし、Display buffer[15..14]だけを
	// PE clear mask / clear colorでクリアする（Appendix B 注3。衝突判定のフラグ用）。
	// 実機は、Video outがfrontを読むときに操作する。SWV=1のスワップ（Vsync）のときは、
	// frontは全ラスターが読まれたあとなので、切り替えた時点で全画素が「未描画」になっているのと同じ 
	if (hidden) {
		if (mQueue.size() < AUR_QUEUE_MAX) {
			PE_PROCESS process = {};
			process.kind = PE_PROCESS_INVALIDATE;
			process.buffer = mFrameBack;
			process.mask = clearMask;
			process.clearColor = clearColor;
			mQueue.push_back(process);
		}
		else {
			C62EMU_LOG_WARN("devices", "AurFrameProcess::swap(): PE process queue is full. Hidden clear was dropped.");
		}
	}
}
//--------------------------------------------------------------------------------------------------
// upload
// Desc		: 積んだ処理をGPUへ送る 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AurFrameProcess::upload()
{
	if (mQueue.empty()) {
		return (0);
	}
	if (mQueue.size() >= AUR_QUEUE_MAX) {
		C62EMU_LOG_WARN("devices", "AurFrameProcess::upload(): PE process queue is full. Processes were dropped.");
	}
	s32 result = mProcessBuff->write(
		mGfxContext->transfer(), mQueue.data(), (u32)mQueue.size() * sizeof(PE_PROCESS));
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "AurFrameProcess::upload(): failed to transfer.");
		return (-1);
	}
	if (!mImageData.empty()) {
		result = mImageBuff->write(
			mGfxContext->transfer(), mImageData.data(), (u32)mImageData.size() * sizeof(u32));
		if (result < 0) {
			C62EMU_LOG_ERROR("devices", "AurFrameProcess::upload(): failed to transfer image.");
			return (-1);
		}
	}

	if (!mSpriteData.empty()) {
		result = mSpriteBuff->write(
			mGfxContext->transfer(), mSpriteData.data(), (u32)mSpriteData.size() * sizeof(u32));
		if (result < 0) {
			C62EMU_LOG_ERROR("devices", "AurFrameProcess::upload(): failed to transfer sprite data.");
			return (-1);
		}
	}

	if (!mTextureData.empty()) {
		result = mTextureBuff->write(
			mGfxContext->transfer(), mTextureData.data(), (u32)mTextureData.size() * sizeof(u32));
		if (result < 0) {
			C62EMU_LOG_ERROR("devices", "AurFrameProcess::upload(): failed to transfer texture.");
			return (-1);
		}
	}

	// Read pixel。エントリと、同じ画素を指すエントリをまとめる表（カウンティングソート）。
	// シェーダーは、自分の画素のエントリだけを見る 
	if (!mReadEntries.empty()) {
		const u32 n = (u32)mReadEntries.size();
		std::vector<u32> entries(n * 2, 0);
		std::vector<u32> start(AUR_PIXELS + 1, 0);
		for (u32 i = 0; i < n; i++) {
			const u32 pos = mReadEntries[i];
			entries[i * 2] = pos;
			if (pos < AUR_PIXELS) {
				start[pos + 1]++;
			}
		}
		for (u32 p = 0; p < AUR_PIXELS; p++) {
			start[p + 1] += start[p];
		}
		std::vector<u32> list(start[AUR_PIXELS] + 1, 0);
		std::vector<u32> cursor(start.begin(), start.end() - 1);
		for (u32 i = 0; i < n; i++) {
			const u32 pos = mReadEntries[i];
			if (pos < AUR_PIXELS) {
				list[cursor[pos]++] = i;
			}
		}
		Transfer *transfer = mGfxContext->transfer();
		if ((mReadBuff->write(transfer, entries.data(), sizeof(u32) * entries.size()) < 0)
			|| (mPixStart->write(transfer, start.data(), sizeof(u32) * start.size()) < 0)
			|| (mPixList->write(transfer, list.data(), sizeof(u32) * list.size()) < 0)) {
			C62EMU_LOG_ERROR("devices", "AurFrameProcess::upload(): failed to transfer read pixel tables.");
			return (-1);
		}
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// draw
// Desc		: PE_PROCESSをバッファへ適用する 
// Param	: 適用する処理の先頭 
//			: 適用する処理の数 
//			: 真=320x200モード 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AurFrameProcess::draw(u32 first, u32 count, bool wide)
{
	if (count == 0) {
		return (0);
	}
	return (ApplyProcesses(first, count, wide, MODE_REAL, 0));
}
//--------------------------------------------------------------------------------------------------
// ApplyProcesses
// Desc		: PE_PROCESSの範囲を、指定のモードで適用する（コンピュートを1回実行して、終わるまで待つ）
// Param	: 適用する処理の先頭、数 
//			: 真=320x200モード 
//			: モード（CONTROL::mode）
//			: 衝突判定の結果を集めるPE_PROCESSの番号+1。0=集めない 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AurFrameProcess::ApplyProcesses(u32 first, u32 count, bool wide, u32 mode, u32 cdTarget)
{
	CONTROL ctl = {first, count, wide ? 1u : 0u, mode, cdTarget, {0, 0, 0}};
	s32 result = mCtl->write(mGfxContext->transfer(), &ctl, sizeof(ctl));
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "AurFrameProcess::ApplyProcesses(): failed to transfer.");
		return (-1);
	}
	return (mCompute->dispatchSync());
}
//--------------------------------------------------------------------------------------------------
// probeCollision
// Desc		: 衝突判定。最後に積んだPE_PROCESS（スプライトの起動）の結果を、GPUで求める。
//			: 実際のバッファは変えない。プローブ用のバッファへ、前回の続きから適用する 
// Param	: 真=320x200モード 
//			: 結果の出力先。フィールドiが bit(4i+3:4i) 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AurFrameProcess::probeCollision(bool wide, u32 *result)
{
	// CAUTION	: プローブ用のバッファへの適用は、その時点までに積んだ処理だけを使う。実際の描画（dispatch()）は、
	//			: フレームの終わりに、あらためて全部適用する 
	
	*result = 0;
	if (mQueue.empty()) {
		return (0);
	}
	const u32 total = (u32)mQueue.size();
	if (upload() < 0) {
		return (-1);
	}

	// 結果を空にする 
	u32 fields[AUR_CD_FIELDS] = {};
	if (mCdBuff->write(mGfxContext->transfer(), fields, sizeof(fields)) < 0) {
		C62EMU_LOG_ERROR("devices", "AurFrameProcess::probeCollision(): failed to clear the result.");
		return (-1);
	}

	// このフレームの最初のプローブ。実際のバッファを、プローブ用のバッファへコピーする 
	if (!mProbeValid) {
		if (ApplyProcesses(0, 0, wide, MODE_COPY_TO_PROBE, 0) < 0) {
			return (-1);
		}
		mProbeValid = true;
		mProbeDone = 0;
	}

	// プローブ用のバッファに未適用の処理を適用する。最後の処理（このスプライトの起動）だけが、結果を集める 
	if (total > mProbeDone) {
		if (ApplyProcesses(mProbeDone, total - mProbeDone, wide, MODE_PROBE, total) < 0) {
			return (-1);
		}
		mProbeDone = total;
	}
	if (mCdBuff->read(mGfxContext->transfer(), fields, sizeof(fields)) < 0) {
		C62EMU_LOG_ERROR("devices", "AurFrameProcess::probeCollision(): failed to read the result.");
		return (-1);
	}
	for (u32 i = 0; i < AUR_CD_FIELDS; i++) {
		*result |= (fields[i] & 0xf) << (i * 4);
	}
	return (0);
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
s32 AurFrameProcess::InitBuffers(ID3D12Device *dev)
{
	DescriptorContext *d = mGfxContext->descriptorContext();
	const u32 count = AUR_BUFF_W * AUR_BUFF_H;

	ComputeBuffer **targets[] = {
		&mFrameBuff[0],
		&mFrameBuff[1],
		&mZBuff,
		&mProbeBuff[0],
		&mProbeBuff[1],
		&mProbeZ
	};
	for (s32 i = 0; i < 6; i++) {
		ComputeBuffer *buff = new ComputeBuffer(d);
		*targets[i] = buff;
		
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
	// 衝突判定の結果。RWBuffer<uint>（u7）。1ワード/フィールド 
	mCdBuff = new ComputeBuffer(d);
	s32 cdResult = mCdBuff->init(
		dev,
		DXGI_FORMAT_R32_UINT,
		ComputeBuffer::VIEW_TYPE_TYPED_UAV,
		AUR_CD_FIELDS,
		sizeof(u32),
		D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	if (cdResult < 0) {
		return (-1);
	}

	// Read pixelのエントリ。RWBuffer<uint>（u3）。2ワード/件 
	mReadBuff = new ComputeBuffer(d);
	s32 result = mReadBuff->init(
		dev,
		DXGI_FORMAT_R32_UINT,
		ComputeBuffer::VIEW_TYPE_TYPED_UAV,
		AUR_READ_MAX * 2,
		sizeof(u32),
		D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	if (result < 0) {
		return (-1);
	}

	// PE_PROCESSのキュー 
	// 確認: StructuredBufferのリソースステートは、このクラスで初めて使うため
	//		NON_PIXEL_SHADER_RESOURCEにしているが、write()での遷移は未確認 
	mProcessBuff = new ComputeBuffer(d);
	result = mProcessBuff->init(
		dev,
		DXGI_FORMAT_UNKNOWN,
		ComputeBuffer::VIEW_TYPE_STRUCTURED_SRV,
		AUR_QUEUE_MAX,
		sizeof(PE_PROCESS),
		D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	if (result < 0) {
		return (-1);
	}

	// Put imageのイメージ。StructuredBuffer<uint>（t1）
	mImageBuff = new ComputeBuffer(d);
	result = mImageBuff->init(
		dev,
		DXGI_FORMAT_UNKNOWN,
		ComputeBuffer::VIEW_TYPE_STRUCTURED_SRV,
		AUR_IMAGE_MAX,
		sizeof(u32),
		D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	if (result < 0) {
		return (-1);
	}

	// テクスチャのスナップショット。StructuredBuffer<uint>（t2）
	mTextureBuff = new ComputeBuffer(d);
	result = mTextureBuff->init(
		dev,
		DXGI_FORMAT_UNKNOWN,
		ComputeBuffer::VIEW_TYPE_STRUCTURED_SRV,
		AUR_TEXTURE_SLOTS * AUR_TEXTURE_WORDS,
		sizeof(u32),
		D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	if (result < 0) {
		return (-1);
	}

	// スプライトのレコードと行パラメータ。StructuredBuffer<uint>（t5）
	mSpriteBuff = new ComputeBuffer(d);
	result = mSpriteBuff->init(
		dev,
		DXGI_FORMAT_UNKNOWN,
		ComputeBuffer::VIEW_TYPE_STRUCTURED_SRV,
		AUR_SPRITE_DATA_MAX,
		sizeof(u32),
		D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	if (result < 0) {
		return (-1);
	}

	// 画素ごとのエントリの表。StructuredBuffer<uint>（t3、t4）
	mPixStart = new ComputeBuffer(d);
	result = mPixStart->init(
		dev,
		DXGI_FORMAT_UNKNOWN,
		ComputeBuffer::VIEW_TYPE_STRUCTURED_SRV,
		AUR_PIXELS + 1,
		sizeof(u32),
		D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	if (result < 0) {
		return (-1);
	}
	mPixList = new ComputeBuffer(d);
	result = mPixList->init(
		dev,
		DXGI_FORMAT_UNKNOWN,
		ComputeBuffer::VIEW_TYPE_STRUCTURED_SRV,
		AUR_READ_MAX + 1,
		sizeof(u32),
		D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	if (result < 0) {
		return (-1);
	}

	// Read pixelの結果の読み戻し先。2面 
	for (s32 i = 0; i < 2; i++) {
		D3D12_HEAP_PROPERTIES hp = {};
		hp.Type = D3D12_HEAP_TYPE_READBACK;
		D3D12_RESOURCE_DESC rd = {};
		rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
		rd.Width = sizeof(u32) * 2 * AUR_READ_MAX;
		rd.Height = 1;
		rd.DepthOrArraySize = 1;
		rd.MipLevels = 1;
		rd.Format = DXGI_FORMAT_UNKNOWN;
		rd.SampleDesc.Count = 1;
		rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
		HRESULT hr = dev->CreateCommittedResource(
			&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST,
			nullptr, IID_PPV_ARGS(&mReadback[i]));
		if (FAILED(hr)) {
			C62EMU_LOG_ERROR("devices", "AurFrameProcess::InitBuffers(): failed to create readback buffer.: 0x%x", hr);
			return (-1);
		}
	}

	// DTTのDisplay bufferの読み戻し先。2面 
	for (s32 i = 0; i < 2; i++) {
		D3D12_HEAP_PROPERTIES hp = {};
		hp.Type = D3D12_HEAP_TYPE_READBACK;
		D3D12_RESOURCE_DESC rd = {};
		rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
		rd.Width = sizeof(u32) * AUR_PIXELS;
		rd.Height = 1;
		rd.DepthOrArraySize = 1;
		rd.MipLevels = 1;
		rd.Format = DXGI_FORMAT_UNKNOWN;
		rd.SampleDesc.Count = 1;
		rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
		HRESULT hr = dev->CreateCommittedResource(
			&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST,
			nullptr, IID_PPV_ARGS(&mDttReadback[i]));
		if (FAILED(hr)) {
			C62EMU_LOG_ERROR("devices", "AurFrameProcess::InitBuffers(): failed to create DTT readback buffer.: 0x%x", hr);
			return (-1);
		}
	}

	// 定数バッファ。CBVは256バイト単位 
	mCtl = new ConstantBuffer(d);
	result = mCtl->init(dev, 256);
	if (result < 0) {
		return (-1);
	}
	return (0);
}

//--------------------------------------------------------------------------------------------------
// 描画コンピュート本体 
//--------------------------------------------------------------------------------------------------
// Processor
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
//			: オーナー 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AurFrameProcess::Processor::Processor(
	GraphicsContext *gfxContext,
	AurFrameProcess *owner)
	: VideoTransfer(gfxContext)
{
	// 破棄してはならない 
	mOwner = owner;
}
//--------------------------------------------------------------------------------------------------
// ~Processor
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AurFrameProcess::Processor::~Processor()
{
}
//--------------------------------------------------------------------------------------------------
// BuildTables
// Desc		: RootSignatureに追加バッファを登録するコールバック 
// Param	: 登録先ルートシグネチャ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurFrameProcess::Processor::BuildTables(RootSignature *rootSig)
{
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_CBV, 0, 1, 0);	// b0 Control 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 0, 1, 0);	// t0 PE_PROCESSのキュー 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 1, 0);	// t1 Put imageのイメージ 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 2, 1, 0);	// t2 テクスチャのスナップショット 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 3, 1, 0);	// t3 画素ごとのエントリの先頭 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 4, 1, 0);	// t4 画素ごとのエントリ番号 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 5, 1, 0);	// t5 スプライトのレコードと行パラメータ 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 0, 1, 0);	// u0 Frame Buffer 0
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 1, 0);	// u1 Frame Buffer 1
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 2, 1, 0);	// u2 Z Buffer 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 3, 1, 0);	// u3 Read pixelのエントリ 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 4, 1, 0);	// u4 プローブ用のFrame Buffer 0
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 5, 1, 0);	// u5 プローブ用のFrame Buffer 1
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 6, 1, 0);	// u6 プローブ用のZ Buffer 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 7, 1, 0);	// u7 衝突判定の結果 
}
//--------------------------------------------------------------------------------------------------
// BindResources
// Desc		: 追加バッファをコマンドリストに追加するコールバック 
// Param	: ID3D12GraphicsCommandList*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurFrameProcess::Processor::BindResources(ID3D12GraphicsCommandList *list)
{
	list->SetComputeRootDescriptorTable(0, mOwner->control()->handleGpu());
	list->SetComputeRootDescriptorTable(1, mOwner->processBuff()->handleGpu());
	list->SetComputeRootDescriptorTable(2, mOwner->imageBuff()->handleGpu());
	list->SetComputeRootDescriptorTable(3, mOwner->textureBuff()->handleGpu());
	list->SetComputeRootDescriptorTable(4, mOwner->pixStartBuff()->handleGpu());
	list->SetComputeRootDescriptorTable(5, mOwner->pixListBuff()->handleGpu());
	list->SetComputeRootDescriptorTable(6, mOwner->spriteBuff()->handleGpu());
	list->SetComputeRootDescriptorTable(7, mOwner->buff(0)->handleGpu());
	list->SetComputeRootDescriptorTable(8, mOwner->buff(1)->handleGpu());
	list->SetComputeRootDescriptorTable(9, mOwner->zbuff()->handleGpu());
	list->SetComputeRootDescriptorTable(10, mOwner->readBuff()->handleGpu());
	list->SetComputeRootDescriptorTable(11, mOwner->probeBuff(0)->handleGpu());
	list->SetComputeRootDescriptorTable(12, mOwner->probeBuff(1)->handleGpu());
	list->SetComputeRootDescriptorTable(13, mOwner->probeZBuff()->handleGpu());
	list->SetComputeRootDescriptorTable(14, mOwner->cdBuff()->handleGpu());
}
//--------------------------------------------------------------------------------------------------
// BarrierResources
// Desc		: リソースバリアコマンド発行 
// Param	: CommandContext*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurFrameProcess::Processor::BarrierResources(CommandContext *cmd)
{
	cmd->resourceBarrier(mOwner->buff(0)->get()->resource());
	cmd->resourceBarrier(mOwner->buff(1)->get()->resource());
	cmd->resourceBarrier(mOwner->zbuff()->get()->resource());
	cmd->resourceBarrier(mOwner->readBuff()->get()->resource());
	cmd->resourceBarrier(mOwner->probeBuff(0)->get()->resource());
	cmd->resourceBarrier(mOwner->probeBuff(1)->get()->resource());
	cmd->resourceBarrier(mOwner->probeZBuff()->get()->resource());
	cmd->resourceBarrier(mOwner->cdBuff()->get()->resource());

	// Read pixelの結果を、読み戻し用バッファへコピーする。CPUは、完了後に、これを読む 
	if (mOwner->copyBytes() > 0) {
		GpuBuffer *src = mOwner->readBuff()->get();
		if (!cmd->hasResource(src->resource())) {
			cmd->initResourceState(src->resource(), src->state());
		}
		cmd->resourceBarrier(src->resource(), D3D12_RESOURCE_STATE_COPY_SOURCE);
		cmd->list()->CopyBufferRegion(
			mOwner->readback(mOwner->copyDest()), 0, src->resource(), 0, mOwner->copyBytes());
		cmd->resourceBarrier(src->resource(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	}

	// DTT。Display bufferを、読み戻し用バッファへコピーする 
	if (mOwner->hasDisplayCopy()) {
		GpuBuffer *src = mOwner->buff(mOwner->displayCopySrc())->get();
		if (!cmd->hasResource(src->resource())) {
			cmd->initResourceState(src->resource(), src->state());
		}
		cmd->resourceBarrier(src->resource(), D3D12_RESOURCE_STATE_COPY_SOURCE);
		cmd->list()->CopyBufferRegion(
			mOwner->displayReadback(mOwner->displayCopyDest()), 0, src->resource(), 0, sizeof(u32) * AUR_PIXELS);
		cmd->resourceBarrier(src->resource(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	}
}

}	// c62emu

