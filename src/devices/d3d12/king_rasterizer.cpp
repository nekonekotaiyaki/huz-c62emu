//--------------------------------------------------------------------------------------------------
// File		: king_rasterizer.cpp
// Desc		: KING シェーダーグルー 
//--------------------------------------------------------------------------------------------------
#include "king_rasterizer.h"
#include "common/logger.h"
#include "devices/d3d12/shader/devices_shader_generated.h"
#include <string.h>

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// KingRasterizer
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
KingRasterizer::KingRasterizer(GraphicsContext *gfxContext)
{
	// 破棄してはならない 
	mGfxContext = gfxContext;

	// その他 
	mFrameListener = nullptr;
	mCompute = nullptr;
	mDots = nullptr;
	mBgLineBuffs = nullptr;
	memset(mLatchedBgLine, 0, sizeof(mLatchedBgLine));
}
//--------------------------------------------------------------------------------------------------
// ~KingRasterizer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
KingRasterizer::~KingRasterizer()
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
s32 KingRasterizer::init(ID3D12Device *dev)
{
	// 出力バッファ 
	s32 result = InitBuffers(dev);
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "KingRasterizer: failed to create buffers.");
		return (-1);
	}

	// 1ラスタ=1グループ（256スレッド）
	VideoTransfer::INIT_PARAM initParam = {1, KING_VERTICAL_RESO, 1};
	Rasterizer *rasterizer = new Rasterizer(mGfxContext, this);
	result = rasterizer->init(dev, gKingRasterizerCsh, gKingRasterizerCshSize, &initParam);
	if (result < 0) {
		delete rasterizer;
		C62EMU_LOG_ERROR("devices", "KingRasterizer: failed to initialize Rasterizer.");
		return (-1);
	}
	mCompute = rasterizer;

	// バッファクリア 
	memset(mLatchedBgLine, 0, sizeof(mLatchedBgLine));

	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 終了処理 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 KingRasterizer::shutdown()
{
	if (mCompute) {
		delete mCompute;
		mCompute = nullptr;
	}
	if (mDots) {
		delete mDots;
		mDots = nullptr;
	}
	if (mBgLineBuffs) {
		delete mBgLineBuffs;
		mBgLineBuffs = nullptr;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// dispatch
// Desc		: ディスパッチ 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 KingRasterizer::dispatch()
{
	if (!mCompute) {
		C62EMU_LOG_WARN("devices", "KingRasterizer::dispatch(): not initialized.");
		return (-1);
	}

	if (mBgLineBuffs) {
		s32 result = mBgLineBuffs->write(
			mGfxContext->transfer(),
			(void*)mLatchedBgLine,
			sizeof(IKingRasterizer::BGLINE) * KING_VERTICAL_RESO);
		if (result < 0) {
			C62EMU_LOG_WARN("devices", "KingRasterizer::dispatch: failed to upload BG line buffers.");
		}
	}

	// 同期ありでディスパッチする 
	s32 result = mCompute->dispatchSync();

	// クリア。次のフレームでラッチされなかったラインは透明になる 
	memset(mLatchedBgLine, 0, sizeof(mLatchedBgLine));

	// フレームの終わりを通知する（RAINBOW がここでラスターを数え直す）
	if (mFrameListener) {
		mFrameListener->onFrameEnd();
	}

	return (result);
}
//--------------------------------------------------------------------------------------------------
// latchBgLine
// Desc		: 描画するラスターのBGデータをラッチする。
//			: BGLINE はそのままGPUバッファの1ラスター分のレイアウトなので、コピーするだけ。
//			: （形式は KingRasterizer.csh の先頭）
// Param	: ラスター（表示ライン 0-239）
//			: BGLINE
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void KingRasterizer::latchBgLine(s32 raster, const BGLINE *line)
{
	// 範囲外は無視 
	if ((raster < 0) || (raster >= KING_VERTICAL_RESO)) {
		return;
	}

	if (line) {
		memcpy(&mLatchedBgLine[raster], line, sizeof(BGLINE));
	}
	else {
		memset(&mLatchedBgLine[raster], 0, sizeof(BGLINE));
	}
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
s32 KingRasterizer::InitBuffers(ID3D12Device *dev)
{
	s32 result;

	// 出力先バッファ（PixelKing）
	mDots = new ComputeBuffer(mGfxContext->descriptorContext());
	result = mDots->init(
		dev,
		DXGI_FORMAT_R32_UINT,
		ComputeBuffer::VIEW_TYPE_TYPED_UAV,
		KING_HORIZONTAL_RESO * KING_VERTICAL_RESO,
		sizeof(u32),
		D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	if (result < 0) {
		return (-1);
	}

	// BGラインバッファ。シェーダーの LINE_UINTS と一致していること 
	static_assert(sizeof(IKingRasterizer::BGLINE) == 1058 * sizeof(u32), "BGLINE layout");
	mBgLineBuffs = new ComputeBuffer(mGfxContext->descriptorContext());
	result = mBgLineBuffs->init(
		dev,
		DXGI_FORMAT_R32_UINT,
		ComputeBuffer::VIEW_TYPE_TYPED_UAV,
		KING_VERTICAL_RESO,
		sizeof(IKingRasterizer::BGLINE),
		D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	if (result < 0) {
		return (-1);
	}

	return (0);
}

//--------------------------------------------------------------------------------------------------
// ラスタライザー本体 
//--------------------------------------------------------------------------------------------------
// Rasterizer
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
//			: KingRasterizer*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
KingRasterizer::Rasterizer::Rasterizer(GraphicsContext *gfxContext, KingRasterizer *owner)
	: VideoTransfer(gfxContext)
{
	mDots = owner->buffer();
	mBgLineBuffs = owner->bgLineBuffs();
}
//--------------------------------------------------------------------------------------------------
// ~Rasterizer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
KingRasterizer::Rasterizer::~Rasterizer()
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
void KingRasterizer::Rasterizer::BuildTables(RootSignature *rootSig)
{
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 0, 1, 0);	// u0 PixelKing出力 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 1, 0);	// u1 BGラインバッファ 
}
//--------------------------------------------------------------------------------------------------
// BindResources
// Desc		: 追加バッファをコマンドリストに追加するコールバック 
// Param	: ID3D12GraphicsCommandList*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void KingRasterizer::Rasterizer::BindResources(ID3D12GraphicsCommandList *list)
{
	list->SetComputeRootDescriptorTable(0, mDots->handleGpu());
	list->SetComputeRootDescriptorTable(1, mBgLineBuffs->handleGpu());
}
//--------------------------------------------------------------------------------------------------
// BarrierResources
// Desc		: リソースバリアコマンド発行 
// Param	: CommandContext*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void KingRasterizer::Rasterizer::BarrierResources(CommandContext *cmd)
{
	// VCEが読む前に確定させる 
	cmd->resourceBarrier(mDots->get()->resource());
}

//--------------------------------------------------------------------------------------------------
// アクセス関数 
//--------------------------------------------------------------------------------------------------
// CreateKingRasterizer
// Desc		: この関数で生成する 
// Param	: D3D12Graphicsへのポインタ 
// Return	: 生成後のポインタ 
//--------------------------------------------------------------------------------------------------
KingRasterizer *CreateKingRasterizer(D3D12Graphics *gfx)
{
	KingRasterizer *rasterizer = new KingRasterizer(gfx->gfxContext());
	s32 result = rasterizer->init(gfx->dev());
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "CreateKingRasterizer is failed");
		delete rasterizer;
		return (nullptr);
	}
	return (rasterizer);
}
//--------------------------------------------------------------------------------------------------
// AsIKingRasterizer
// Desc		: IKingRasterizerにキャストして返す 
// Param	: KingRasterizerのポインタ 
// Return	: IKingRasterizer*
//--------------------------------------------------------------------------------------------------
IKingRasterizer *AsIKingRasterizer(KingRasterizer *rasterizer)
{
	return (static_cast<IKingRasterizer*>(rasterizer));
}

}	// c62emu
