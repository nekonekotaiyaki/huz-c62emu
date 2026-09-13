//--------------------------------------------------------------------------------------------------
// File		: compute_videoout.cpp
// Desc		: ビデオアウト用のコンピュートクラス 
//--------------------------------------------------------------------------------------------------
#include "compute_videoout.h"
#include "common/logger.h"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// ComputeVideoOut
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ComputeVideoOut::ComputeVideoOut(GraphicsContext *gfxContext)
	: Compute(gfxContext)
{
	mCount = 0;
	mTexture = nullptr;
	mConstantBuff = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~ComputeVideoOut
// Descq	: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ComputeVideoOut::~ComputeVideoOut()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ID3D12Device*
//			: シェーダー 
//			: セーダーサイズ 
//			: 初期化パラメータ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ComputeVideoOut::init(ID3D12Device *dev, const u8 *cs, u32 csSize, void *param)
{
	INIT_PARAM *initParam = (INIT_PARAM*)param;
	s32 result;

	// ディスパッチグループ数を設定 
	SetDispatchGroups(initParam->groupX, initParam->groupY, initParam->groupZ);

	// RootSignatureを作る 
	mRootSignature = new RootSignature();
	mRootSignature->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 0, 1, 0);		// u0
	mRootSignature->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_CBV, 0, 1, 0);		// b0
	BuildAdditionalTables(mRootSignature);
	result = mRootSignature->build(dev, D3D12_ROOT_SIGNATURE_FLAG_NONE);
	if (result < 0) {
		return (-1);
	}

	// PipelineStateを作る（RootSignatureを作ったあと） 
	result = CreatePipelineState(dev, cs, csSize);
	if (result < 0) {
		return (-1);
	}

	// フェンス作成 
	mFence = new Fence();
	result = mFence->init(dev, mGfxContext->computeCmdQueue());
	if (result < 0) {
		return (-1);
	}

	// テクスチャを生成 
	mTexture = new Texture2D(mGfxContext->descriptorContext());
	result = mTexture->init(
		dev,
		DXGI_FORMAT_R32_UINT,
		initParam->w,
		initParam->h,
		D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	if (result < 0) {
		return (-1);
	}

	// 定数バッファ作成 
	mConstantBuff = new ConstantBuffer(mGfxContext->descriptorContext());
	result = mConstantBuff->init(dev, sizeof(u32));
	if (result < 0) {
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 ComputeVideoOut::shutdown()
{
	if (mConstantBuff) {
		delete mConstantBuff;
		mConstantBuff = nullptr;
	}
	if (mTexture) {
		delete mTexture;
		mTexture = nullptr;
	}

	// 基底クラスのメンバ 
	ReleasePipelineState();
	if (mRootSignature) {
		delete mRootSignature;
		mRootSignature = nullptr;
	}
	if (mFence) {
		delete mFence;
		mFence = nullptr;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// dispatch
// Desc		: ディスパッチ 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 ComputeVideoOut::dispatch()
{
	// 定数バッファを転送 
	s32 result = mConstantBuff->write(mGfxContext->transfer(), &mCount, sizeof(u32));
	if (result < 0) {
		return (-1);
	}

	// コンピュート用のコマンド発行をする 
	CommandContext *computeCmd = mGfxContext->computeCommand();
	ID3D12CommandQueue *queue = mGfxContext->computeCmdQueue();

	// リセット 
	computeCmd->reset();

	// テクスチャの状態を変更  
	// 初期化時のステートはCOMMON。その後UAV。
	// ここでは遷移しない。いじったらUAVに戻してね 
	GpuBuffer *buff = mTexture->get();
	ID3D12Resource *res = buff->resource();
	if (!computeCmd->hasResource(res)) {
		computeCmd->initResourceState(res, buff->initialState());
		computeCmd->resourceBarrier(res, buff->state());
	}

	// ディスクリプタヒープ 
	DescriptorContext *descriptorContext = mGfxContext->descriptorContext();
	ID3D12DescriptorHeap *heaps[] = {descriptorContext->heap(DESCRIPTOR_TYPE_CBV_SRV_UAV)};

	// コマンド 
	ID3D12GraphicsCommandList *list = computeCmd->list();
	list->SetComputeRootSignature(mRootSignature->get());
	list->SetPipelineState(mPipelineState);
	list->SetDescriptorHeaps(1, heaps);
	list->SetComputeRootDescriptorTable(0, mTexture->handleGpu(1));		// UAV
	list->SetComputeRootDescriptorTable(1, mConstantBuff->handleGpu());	// CBV
	BindAdditionalResources(list);
	list->Dispatch(mGroupX, mGroupY, mGroupZ);

	// UAVバリア 
	computeCmd->resourceBarrier(res);

	// 閉じ 
	computeCmd->finish();

	// コマンド実行 
	ID3D12CommandList *cmdLists[] = {list};
	queue->ExecuteCommandLists(1, cmdLists);

	// 終了待ち  
	mFence->syncGpu();

	// カウンターを更新 
	mCount++;
	return (0);
}

}	// c62emu

