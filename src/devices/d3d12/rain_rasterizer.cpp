//--------------------------------------------------------------------------------------------------
// File		: rain_rasterizer.cpp
// Desc		: RAINBOW シェーダーグルー 
//--------------------------------------------------------------------------------------------------
#include "common/profile.h"
#include "rain_rasterizer.h"
#include "common/logger.h"
#include "devices/d3d12/shader/devices_shader_generated.h"
#include <string.h>

namespace c62emu {

#define	RAIN_COEF_PER_BLOCK		(C62EMU_RAIN_MCUS_PER_BLOCK * 6 * 64)
#define	RAIN_RASTER_UINTS		(8)

//--------------------------------------------------------------------------------------------------
// RainRasterizer
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
RainRasterizer::RainRasterizer(GraphicsContext *gfxContext)
{
	// 破棄してはならない 
	mGfxContext = gfxContext;

	mDecode = nullptr;
	mRle = nullptr;
	mOutput = nullptr;
	mPixelRainbow = nullptr;
	mSlotPix = nullptr;
	mSlotMeta = nullptr;
	mRasters = nullptr;
	mCtrl = nullptr;
	mCoef = nullptr;
	mCorr = nullptr;
	mRleBuff = nullptr;
	mRleSize = nullptr;
	mPending = 0;
	mRasterCount = 0;

	mCtrlCpu.assign(4 + (RAIN_MAX_PENDING * 4), 0);
	mCoefCpu.assign((size_t)RAIN_MAX_PENDING * RAIN_COEF_PER_BLOCK, 0);
	mCorrCpu.assign(RAIN_MAX_PENDING * C62EMU_RAIN_MCUS_PER_BLOCK, 0);
	mRleCpu.assign((size_t)RAIN_MAX_PENDING * RAIN_RLE_UINTS, 0);
	mRleSizeCpu.assign(RAIN_MAX_PENDING, 0);
	mSlotMetaCpu.assign(C62EMU_RAIN_SLOTS * 4, 0);
	mRasterCpu.assign(RAIN_MAX_RASTERS * RAIN_RASTER_UINTS, 0);
}
//--------------------------------------------------------------------------------------------------
// ~RainRasterizer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
RainRasterizer::~RainRasterizer()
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
s32 RainRasterizer::init(ID3D12Device *dev)
{
	s32 result = InitBuffers(dev);
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "RainRasterizer: failed to create buffers.");
		return (-1);
	}

	// 1. IDCT + パック。MCU(16) x ブロック(最大)
	mDecode = CreatePass(dev, gRainDecodeCsh, gRainDecodeCshSize,
		{mCtrl, mCoef, mCorr, mSlotPix}, mSlotPix, 16, RAIN_MAX_PENDING);

	// 2. RLE 展開。ブロックごとに 1 グループ 
	mRle = CreatePass(dev, gRainRleCsh, gRainRleCshSize,
		{mCtrl, mRleBuff, mRleSize, mSlotPix}, mSlotPix, 1, RAIN_MAX_PENDING);

	// 3. 出力。1 ラスター = 1 グループ（256 スレッド）
	mOutput = CreatePass(dev, gRainRasterizerCsh, gRainRasterizerCshSize,
		{mPixelRainbow, mSlotPix, mSlotMeta, mRasters}, mPixelRainbow, 1, RAIN_VERTICAL_RESO);

	if (!mDecode || !mRle || !mOutput) {
		C62EMU_LOG_ERROR("devices", "RainRasterizer: failed to initialize passes.");
		return (-1);
	}

	// 出力は最初は透明 
	std::fill(mRasterCpu.begin(), mRasterCpu.end(), 0xffffffffu);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 終了処理 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 RainRasterizer::shutdown()
{
	if (mDecode) {
		delete mDecode;
		mDecode = nullptr;
	}
	if (mRle) {
		delete mRle;
		mRle = nullptr;
	}
	if (mOutput) {
		delete mOutput;
		mOutput = nullptr;
	}
	if (mPixelRainbow) {
		delete mPixelRainbow;
		mPixelRainbow = nullptr;
	}
	if (mSlotPix) {
		delete mSlotPix;
		mSlotPix = nullptr;
	}
	if (mSlotMeta) {
		delete mSlotMeta;
		mSlotMeta = nullptr;
	}
	if (mRasters) {
		delete mRasters;	
		mRasters = nullptr;
	}
	if (mCtrl) {
		delete mCtrl;
		mCtrl = nullptr;
	}
	if (mCoef) {
		delete mCoef;
		mCoef = nullptr;
	}
	if (mCorr) {
		delete mCorr;
		mCorr = nullptr;
	}
	if (mRleBuff) {
		delete mRleBuff;
		mRleBuff = nullptr;
	}
	if (mRleSize) {
		delete mRleSize;
		mRleSize = nullptr;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// dispatch
// Desc		: 1 フレームぶんを処理して PixelRainbow を作る。VCE の output() より前に呼ばれる 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RainRasterizer::dispatch()
{
	if (!mOutput) {
		C62EMU_LOG_WARN("devices", "RainRasterizer::dispatch(): not initialized.");
		return (-1);
	}

	Transfer *transfer = mGfxContext->transfer();
	s32 result = 0;

	// このフレームでラッチされたブロックを伸長する 
	if (mPending > 0) {
		mCtrlCpu[0] = (u32)mPending;
		mCtrl->write(transfer, mCtrlCpu.data(), (u32)(mCtrlCpu.size() * sizeof(u32)));
		mCoef->write(transfer, mCoefCpu.data(), (u32)((size_t)mPending * RAIN_COEF_PER_BLOCK * sizeof(u32)));
		mCorr->write(transfer, mCorrCpu.data(),
			(u32)(mPending * C62EMU_RAIN_MCUS_PER_BLOCK * sizeof(u32)));
		mRleBuff->write(transfer, mRleCpu.data(), (u32)((size_t)mPending * RAIN_RLE_UINTS * sizeof(u32)));
		mRleSize->write(transfer, mRleSizeCpu.data(), (u32)(mPending * sizeof(u32)));
		mSlotMeta->write(transfer, mSlotMetaCpu.data(), (u32)(mSlotMetaCpu.size() * sizeof(u32)));

		if (mDecode->dispatchSync() < 0) {
			result = -1;
		}
		if (mRle->dispatchSync() < 0) {
			result = -1;
		}
	}

	// 出力 
	mRasters->write(transfer, mRasterCpu.data(), (u32)(mRasterCpu.size() * sizeof(u32)));
	if (mOutput->dispatchSync() < 0) {
		result = -1;
	}

	// 次のフレーム。ラッチされなかったラスターは透明 
	mPending = 0;
	mRasterCount = 0;
	std::fill(mRasterCpu.begin(), mRasterCpu.end(), 0xffffffffu);
	return (result);
}
//--------------------------------------------------------------------------------------------------
// onFrameEnd
// Desc		: フレームの終わりの通知。ここまでにラッチしたぶんを処理して、ラスターの数え直しを始める 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void RainRasterizer::onFrameEnd()
{
	{
		C62EMU_PROFILE_SCOPE(profile::gDispatch);
		dispatch();
	}

#if C62EMU_PROFILE
	// 60 フレームごとに、1 フレームあたりの平均 ms を出す 
	static u32 sFrames = 0;
	static double sLast = profile::now();
	if (++sFrames >= 60) {
		double t = profile::now();
		double frameMs = (t - sLast) * 1000.0 / sFrames;
		double kr = profile::gKr.sec * 1000.0 / sFrames;
		double disp = profile::gDispatch.sec * 1000.0 / sFrames;
		double machine = profile::gMachine.sec * 1000.0 / sFrames;
		double draw = profile::gDraw.sec * 1000.0 / sFrames;
		double sleepMs = profile::gSleep.sec * 1000.0 / sFrames;
		C62EMU_LOG_INFO("devices",
			"profile: frame=%.2f | machine=%.2f (kr+decode=%.2f dispatch=%.2f rest=%.2f) draw=%.2f sleep=%.2f other=%.2f",
			frameMs, machine, kr, disp, machine - kr - disp, draw, sleepMs, frameMs - machine - draw - sleepMs);
		profile::gKr.sec = 0.0;
		profile::gDispatch.sec = 0.0;
		profile::gMachine.sec = 0.0;
		profile::gSleep.sec = 0.0;
		profile::gDraw.sec = 0.0;
		sFrames = 0;
		sLast = t;
	}
#endif
}
//--------------------------------------------------------------------------------------------------
// latchBlock
// Desc		: R-RAM のスワップで、書き込み済みのブロックを受け取る 
// Param	: スロット番号 
//			: ブロック（呼び出しの間だけ有効）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void RainRasterizer::latchBlock(s32 slot, const BLOCK *block)
{
	if ((slot < 0) || (slot >= C62EMU_RAIN_SLOTS) || !block) {
		return;
	}
	if (mPending >= RAIN_MAX_PENDING) {
		C62EMU_LOG_WARN("devices", "RainRasterizer::latchBlock: too many blocks in a frame.");
		return;
	}

	s32 b = mPending++;
	u32 *ctrl = &mCtrlCpu[4 + (b * 4)];
	ctrl[0] = (u32)slot;
	ctrl[1] = block->kind;
	ctrl[2] = block->fts;
	ctrl[3] = block->pltBits;

	mSlotMetaCpu[(slot * 4) + 0] = block->kind;
	mSlotMetaCpu[(slot * 4) + 1] = block->fts;

	if (block->kind == KIND_DCT) {
		// 係数は float にして渡す 
		float *dst = (float*)&mCoefCpu[(size_t)b * RAIN_COEF_PER_BLOCK];
		for (s32 i = 0; i < RAIN_COEF_PER_BLOCK; i++) {
			dst[i] = (float)block->coef[i];
		}
		for (s32 m = 0; m < C62EMU_RAIN_MCUS_PER_BLOCK; m++) {
			mCorrCpu[(b * C62EMU_RAIN_MCUS_PER_BLOCK) + m] =
				((u32)block->corr[(m * 3) + 0] << 16) |
				((u32)block->corr[(m * 3) + 1] << 8) |
				((u32)block->corr[(m * 3) + 2]);
		}
	}
	else {
		u32 size = block->rleSize;
		if (size > (RAIN_RLE_UINTS * sizeof(u32))) {
			size = RAIN_RLE_UINTS * sizeof(u32);
		}
		memcpy(&mRleCpu[(size_t)b * RAIN_RLE_UINTS], block->rle, size);
		mRleSizeCpu[b] = size;
	}
}
//--------------------------------------------------------------------------------------------------
// latchRaster
// Desc		: ラスターごとの出力情報。呼び出し回数がラスター番号 
// Param	: RASTER 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void RainRasterizer::latchRaster(const RASTER *raster)
{
	if (mRasterCount >= RAIN_MAX_RASTERS) {
		return;
	}
	u32 *dst = &mRasterCpu[mRasterCount * RAIN_RASTER_UINTS];
	mRasterCount++;

	dst[0] = (u32)raster->slot;
	dst[1] = (u32)raster->row;
	dst[2] = (u32)raster->scx;
	dst[3] = raster->cylinder;
	dst[4] = raster->filterB;
	dst[5] = (u32)raster->nextSlot;
	dst[6] = (u32)raster->hsr;	// CAUTION: HSR は現状シェーダーで使わない 
	dst[7] = 0;
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// CreateBuffer
// Desc		: R32_UINT のバッファを作る 
// Param	: ID3D12Device*
//			: 要素数 
// Return	: バッファ。失敗したら nullptr 
//--------------------------------------------------------------------------------------------------
ComputeBuffer *RainRasterizer::CreateBuffer(ID3D12Device *dev, u32 count)
{
	ComputeBuffer *buf = new ComputeBuffer(mGfxContext->descriptorContext());
	s32 result = buf->init(
		dev,
		DXGI_FORMAT_R32_UINT,
		ComputeBuffer::VIEW_TYPE_TYPED_UAV,
		count,
		sizeof(u32),
		D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	if (result < 0) {
		delete buf;
		return (nullptr);
	}
	return (buf);
}
//--------------------------------------------------------------------------------------------------
// InitBuffers
// Desc		: バッファの初期化 
// Param	: ID3D12Device*
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 RainRasterizer::InitBuffers(ID3D12Device *dev)
{
	mPixelRainbow = CreateBuffer(dev, RAIN_HORIZONTAL_RESO * RAIN_VERTICAL_RESO);
	mSlotPix = CreateBuffer(dev, C62EMU_RAIN_SLOTS * C62EMU_RAIN_BLOCK_PIXELS);
	mSlotMeta = CreateBuffer(dev, C62EMU_RAIN_SLOTS * 4);
	mRasters = CreateBuffer(dev, RAIN_MAX_RASTERS * RAIN_RASTER_UINTS);
	mCtrl = CreateBuffer(dev, 4 + (RAIN_MAX_PENDING * 4));
	mCoef = CreateBuffer(dev, RAIN_MAX_PENDING * RAIN_COEF_PER_BLOCK);
	mCorr = CreateBuffer(dev, RAIN_MAX_PENDING * C62EMU_RAIN_MCUS_PER_BLOCK);
	mRleBuff = CreateBuffer(dev, RAIN_MAX_PENDING * RAIN_RLE_UINTS);
	mRleSize = CreateBuffer(dev, RAIN_MAX_PENDING);

	if (!mPixelRainbow || !mSlotPix || !mSlotMeta || !mRasters || !mCtrl || !mCoef || !mCorr ||
		!mRleBuff || !mRleSize) {
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// CreatePass
// Desc		: コンピュートパスを生成する 
// Param	: ID3D12Device*
//			: シェーダー 
//			: シェーダーサイズ 
//			: u0 から順に束ねるバッファ 
//			: 書き込み後にバリアを入れるバッファ 
//			: グループ数 X, Y 
// Return	: パス。失敗したら nullptr 
//--------------------------------------------------------------------------------------------------
RainRasterizer::Pass *RainRasterizer::CreatePass(ID3D12Device *dev, const u8 *cs, u32 size,
	const std::vector<ComputeBuffer*> &bufs, ComputeBuffer *out, u32 gx, u32 gy)
{
	VideoTransfer::INIT_PARAM initParam = {gx, gy, 1};
	Pass *pass = new Pass(mGfxContext, bufs, out);
	if (pass->init(dev, cs, size, &initParam) < 0) {
		delete pass;
		return (nullptr);
	}
	return (pass);
}
//--------------------------------------------------------------------------------------------------
// パス 
//--------------------------------------------------------------------------------------------------
// Pass
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
//			: u0 から順に束ねるバッファ 
//			: バリアを入れるバッファ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
RainRasterizer::Pass::Pass(GraphicsContext *gfxContext, const std::vector<ComputeBuffer*> &bufs,
	ComputeBuffer *out)
	: VideoTransfer(gfxContext)
{
	mBufs = bufs;
	mOut = out;
}
//--------------------------------------------------------------------------------------------------
// ~Pass
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
RainRasterizer::Pass::~Pass()
{
}
//--------------------------------------------------------------------------------------------------
// BuildTables
// Desc		: RootSignatureに追加バッファを登録するコールバック 
// Param	: 登録先ルートシグネチャ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void RainRasterizer::Pass::BuildTables(RootSignature *rootSig)
{
	for (u32 i = 0; i < (u32)mBufs.size(); i++) {
		rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, i, 1, 0);	// u(i)
	}
}
//--------------------------------------------------------------------------------------------------
// BindResources
// Desc		: 追加バッファをコマンドリストに追加するコールバック 
// Param	: ID3D12GraphicsCommandList*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void RainRasterizer::Pass::BindResources(ID3D12GraphicsCommandList *list)
{
	for (u32 i = 0; i < (u32)mBufs.size(); i++) {
		list->SetComputeRootDescriptorTable(i, mBufs[i]->handleGpu());
	}
}
//--------------------------------------------------------------------------------------------------
// BarrierResources
// Desc		: リソースバリアコマンド発行 
// Param	: CommandContext*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void RainRasterizer::Pass::BarrierResources(CommandContext *cmd)
{
	// 次のパス（または VCE）が読む前に確定させる 
	cmd->resourceBarrier(mOut->get()->resource());
}
//--------------------------------------------------------------------------------------------------
// アクセス関数 
//--------------------------------------------------------------------------------------------------
// CreateRainRasterizer
// Desc		: この関数で生成する 
// Param	: D3D12Graphicsへのポインタ 
// Return	: 生成後のポインタ 
//--------------------------------------------------------------------------------------------------
RainRasterizer *CreateRainRasterizer(D3D12Graphics *gfx)
{
	RainRasterizer *rasterizer = new RainRasterizer(gfx->gfxContext());
	s32 result = rasterizer->init(gfx->dev());
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "CreateRainRasterizer is failed");
		delete rasterizer;
		return (nullptr);
	}
	return (rasterizer);
}
//--------------------------------------------------------------------------------------------------
// AsIRainRasterizer
// Desc		: IRainRasterizerにキャストして返す 
// Param	: RainRasterizerのポインタ 
// Return	: IRainRasterizer*
//--------------------------------------------------------------------------------------------------
IRainRasterizer *AsIRainRasterizer(RainRasterizer *rasterizer)
{
	return (static_cast<IRainRasterizer*>(rasterizer));
}

}	// c62emu
