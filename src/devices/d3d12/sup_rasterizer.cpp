//--------------------------------------------------------------------------------------------------
// File		: sup_rasterizer.cpp
// Desc		: 7up シェーダーグルー 
//--------------------------------------------------------------------------------------------------
#include "sup_rasterizer.h"
#include "common/logger.h"
#include "devices/d3d12/shader/devices_shader_generated.h"
#include <string.h>

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// SupRasterizer
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SupRasterizer::SupRasterizer(GraphicsContext *gfxContext)
{
	// 破棄してはならない 
	mGfxContext = gfxContext;

	// その他 
	mCompute = nullptr;
	mDots = nullptr;
	mSpLineBuffs = nullptr;
	mBgLineBuffs = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~SupRasterizer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SupRasterizer::~SupRasterizer()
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
s32 SupRasterizer::init(ID3D12Device *dev)
{
	// 出力バッファ 
	s32 result = InitBuffers(dev);
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "SupRasterizer: failed to create dot buffer.");
		return (-1);
	}

	// 1ラスタ=1グループ（256スレッド）
	VideoTransfer::INIT_PARAM initParam = {1, SUP_VERTICAL_RESO, 1};
	Rasterizer *rasterizer = new Rasterizer(mGfxContext, this);
	result = rasterizer->init(dev, gSupRasterizerCsh, gSupRasterizerCshSize, &initParam);
	if (result < 0) {
		delete rasterizer;
		C62EMU_LOG_ERROR("devices", "SupRasterizer: failed to initialize Rasterizer.");
		return (-1);
	}
	mCompute = rasterizer;
	
	// バッファクリア 
	memset(mLatchedSpLineBuff, 0, sizeof(u32) * SUP_VERTICAL_RESO * SUP_SP_LINEBUFF_SIZE);
	memset(mLatchedBgLineBuff, 0, sizeof(u32) * SUP_VERTICAL_RESO * SUP_BG_LINEBUFF_SIZE);

	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 終了処理 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 SupRasterizer::shutdown()
{
	if (mCompute) {
		delete mCompute;
		mCompute = nullptr;
	}
	if (mDots) {
		delete mDots;
		mDots = nullptr;
	}
	if (mSpLineBuffs) {
		delete mSpLineBuffs;
		mSpLineBuffs = nullptr;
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
s32 SupRasterizer::dispatch()
{
	if (!mCompute) {
		C62EMU_LOG_WARN("devices", "SupRasterizer::dispatch(): not initialized.");
		return (-1);
	}

	s32 result;

	if (mSpLineBuffs) {
		result = mSpLineBuffs->write(
			mGfxContext->transfer(),
			(void*)mLatchedSpLineBuff,
			sizeof(u32) * SUP_SP_LINEBUFF_SIZE * SUP_VERTICAL_RESO);
		if (result < 0) {
			C62EMU_LOG_WARN("devices", "SupRasterizer::dispatch: failed to upload sprite line buffers.");
		}
	}
	if (mBgLineBuffs) {
		result = mBgLineBuffs->write(
			mGfxContext->transfer(),
			(void*)mLatchedBgLineBuff,
			sizeof(u32) * SUP_BG_LINEBUFF_SIZE * SUP_VERTICAL_RESO);
		if (result < 0) {
			C62EMU_LOG_WARN("devices", "SupRasterizer::dispatch: failed to upload BG line buffers.");
		}
	}

	// 同期ありでディスパッチする 
	result = mCompute->dispatchSync();

	// クリア 
	memset(mLatchedSpLineBuff, 0, sizeof(u32) * SUP_VERTICAL_RESO * SUP_SP_LINEBUFF_SIZE);
	memset(mLatchedBgLineBuff, 0, sizeof(u32) * SUP_VERTICAL_RESO * SUP_BG_LINEBUFF_SIZE);

	return (result);
}
//--------------------------------------------------------------------------------------------------
// latchSpriteLine
// Desc		: 描画するラスターのスプライトラインデータをラッチする 
// Param	: ラスター 
//			: ラインバッファ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SupRasterizer::latchSpriteLine(s32 raster, const u16 *lineBuff)
{
	// 範囲外は無視 
	if ((raster < 0) || (raster >= SUP_VERTICAL_RESO)) {
		return;
	}

	u32 *latched = &mLatchedSpLineBuff[raster][0];
	if (lineBuff) {
		for (s32 i = 0; i < SUP_SP_LINEBUFF_SIZE; i++) {
			latched[i] = (u32)lineBuff[i];
		}
	}
	else {
		memset(latched, 0, sizeof(u32) * SUP_SP_LINEBUFF_SIZE);
	}
}
//--------------------------------------------------------------------------------------------------
// latchBgLine
// Desc		: 描画するラスターのバックグランドラインデータをラッチする 
// Param	: ラスター 
//			: ラインバッファ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SupRasterizer::latchBgLine(s32 raster, const u32 *lineBuff)
{
	// 範囲外は無視 
	if ((raster < 0) || (raster >= SUP_VERTICAL_RESO)) {
		return;
	}

	u32 *latched = &mLatchedBgLineBuff[raster][0];
	if (lineBuff) {
		memcpy(latched, lineBuff, sizeof(u32) * SUP_BG_LINEBUFF_SIZE);
	}
	else {
		memset(latched, 0, sizeof(u32) * SUP_BG_LINEBUFF_SIZE);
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
s32 SupRasterizer::InitBuffers(ID3D12Device *dev)
{
	s32 result;

	// 出力先バッファ 
	mDots = new ComputeBuffer(mGfxContext->descriptorContext());
	result = mDots->init(
		dev,
		DXGI_FORMAT_R32_UINT,
		ComputeBuffer::VIEW_TYPE_TYPED_UAV,
		SUP_HORIZONTAL_RESO * SUP_VERTICAL_RESO,
		sizeof(u32),
		D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	if (result < 0) {
		return (-1);
	}

	// スプライトラインバッファ 
	mSpLineBuffs = new ComputeBuffer(mGfxContext->descriptorContext());
	result = mSpLineBuffs->init(
		dev,
		DXGI_FORMAT_R32_UINT,
		ComputeBuffer::VIEW_TYPE_TYPED_UAV,
		SUP_VERTICAL_RESO,
		SUP_SP_LINEBUFF_SIZE * sizeof(u32),
		D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	if (result < 0) {
		return (-1);
	}

	// バックグランドラインバッファ 
	mBgLineBuffs = new ComputeBuffer(mGfxContext->descriptorContext());
	result = mBgLineBuffs->init(
		dev,
		DXGI_FORMAT_R32_UINT,
		ComputeBuffer::VIEW_TYPE_TYPED_UAV,
		SUP_VERTICAL_RESO,
		SUP_BG_LINEBUFF_SIZE * sizeof(u32),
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
//			: SupRasterizer*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SupRasterizer::Rasterizer::Rasterizer(GraphicsContext *gfxContext, SupRasterizer *owner)
	: VideoTransfer(gfxContext)
{
	mDots = owner->dots();
	mSpLineBuffs = owner->spLineBuffs();
	mBgLineBuffs = owner->bgLineBuffs();
}
//--------------------------------------------------------------------------------------------------
// ~Rasterizer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SupRasterizer::Rasterizer::~Rasterizer()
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
void SupRasterizer::Rasterizer::BuildTables(RootSignature *rootSig)
{
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 0, 1, 0);	// u0 ドット出力 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 1, 0);	// u1 SPラインバッファ 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 2, 1, 0);	// u2 BGラインバッファ 
}
//--------------------------------------------------------------------------------------------------
// BindResources
// Desc		: 追加バッファをコマンドリストに追加するコールバック 
// Param	: ID3D12GraphicsCommandList*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SupRasterizer::Rasterizer::BindResources(ID3D12GraphicsCommandList *list)
{
	list->SetComputeRootDescriptorTable(0, mDots->handleGpu());
	list->SetComputeRootDescriptorTable(1, mSpLineBuffs->handleGpu());
	list->SetComputeRootDescriptorTable(2, mBgLineBuffs->handleGpu());
}
//--------------------------------------------------------------------------------------------------
// BarrierResources
// Desc		: リソースバリアコマンド発行 
// Param	: CommandContext*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SupRasterizer::Rasterizer::BarrierResources(CommandContext *cmd)
{
	// NtVdcSelが読む前に確定させる 
	cmd->resourceBarrier(mDots->get()->resource());
}

//--------------------------------------------------------------------------------------------------
// アクセス関数 
//--------------------------------------------------------------------------------------------------
// CreateSupRasterizer
// Desc		: この関数で生成する 
// Param	: D3D12Graphicsへのポインタ 
// Return	: 生成後のポインタ 
//--------------------------------------------------------------------------------------------------
SupRasterizer *CreateSupRasterizer(D3D12Graphics *gfx)
{
	SupRasterizer *rasterizer = new SupRasterizer(gfx->gfxContext());
	s32 result = rasterizer->init(gfx->dev());
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "CreateSupRasterizer is failed");
		delete rasterizer;
		return (nullptr);
	}
	return (rasterizer);
}
//--------------------------------------------------------------------------------------------------
// AsIRasterizer
// Desc		: IRasterizerにキャストして返す 
// Param	: SupRasterizerのポインタ 
// Return	: IRasterizer*
//--------------------------------------------------------------------------------------------------
ISupRasterizer *AsISupRasterizer(SupRasterizer *rasterizer)
{
	return (static_cast<ISupRasterizer*>(rasterizer));
}

}	// c62emu

