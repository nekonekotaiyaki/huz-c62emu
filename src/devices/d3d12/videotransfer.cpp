//--------------------------------------------------------------------------------------------------
// File		: videotransfer.cpp
// Desc		: VCEへのデータ転送クラス 
//--------------------------------------------------------------------------------------------------
#include "videotransfer.h"
#include "common/logger.h"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// VideoTransfer
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
VideoTransfer::VideoTransfer(GraphicsContext *gfxContext)
	: Compute(gfxContext)
{
}
//--------------------------------------------------------------------------------------------------
// ~VideoTransfer
// Descq	: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
VideoTransfer::~VideoTransfer()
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
s32 VideoTransfer::init(ID3D12Device *dev, const u8 *cs, u32 csSize, void *param)
{
	INIT_PARAM *initParam = (INIT_PARAM*)param;
	s32 result;

	// ディスパッチグループ数を設定 
	SetDispatchGroups(initParam->groupX, initParam->groupY, initParam->groupZ);

	// RootSignatureを作る 
	mRootSignature = new RootSignature();
	BuildTables(mRootSignature);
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
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 VideoTransfer::shutdown()
{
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
s32 VideoTransfer::dispatch()
{
	// コンピュート用のコマンド発行をする 
	CommandContext *computeCmd = mGfxContext->computeCommand();
	ID3D12CommandQueue *queue = mGfxContext->computeCmdQueue();

	// リセット 
	computeCmd->reset();

	// ディスクリプタヒープ 
	DescriptorContext *descriptorContext = mGfxContext->descriptorContext();
	ID3D12DescriptorHeap *heaps[] = {descriptorContext->heap(DESCRIPTOR_TYPE_CBV_SRV_UAV)};

	// コマンド 
	ID3D12GraphicsCommandList *list = computeCmd->list();
	list->SetComputeRootSignature(mRootSignature->get());
	list->SetPipelineState(mPipelineState);
	list->SetDescriptorHeaps(1, heaps);
	BindResources(list);
	list->Dispatch(mGroupX, mGroupY, mGroupZ);

	// UAVバリア 
	BarrierResources(computeCmd);

	// 閉じ 
	computeCmd->finish();

	// コマンド実行 
	ID3D12CommandList *cmdLists[] = {list};
	queue->ExecuteCommandLists(1, cmdLists);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// dispatchSync
// Desc		: ディスパッチ後終了待ち 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 VideoTransfer::dispatchSync()
{
	s32 result = dispatch();
	if (result == 0) {
		sync();
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// sync
// Desc		: 完了待ち 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 VideoTransfer::sync()
{
	// ComputeVideoOutと同じ呼び出し。ExecuteCommandLists後に呼ぶこと 
	mFence->syncGpu();
	return (0);	
}

//--------------------------------------------------------------------------------------------------
// signal
// Desc		: dispatch()したところまでの完了を確認できるように、シグナルを送る。待たない 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 VideoTransfer::signal()
{
	return (mFence->signal());
}
//--------------------------------------------------------------------------------------------------
// isDone
// Desc		: signal()した処理が終わったか。待たない 
// Param	: なし 
// Return	: 真=終わった 
//--------------------------------------------------------------------------------------------------
bool VideoTransfer::isDone()
{
	return (mFence->isDone());
}

}	// c62emu

