//--------------------------------------------------------------------------------------------------
// File		: compute.cpp
// Desc		: コンピュートシェーダーオブジェクト基底クラス 
//--------------------------------------------------------------------------------------------------
#include "compute.h"
#include "common/logger.h"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// Compute
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Compute::Compute(GraphicsContext *gfxContext)
{
	// 絶対破棄しちゃだめ 
	mGfxContext = gfxContext;

	// 破棄して良いメンバー 
	mFence = nullptr;
	mRootSignature = nullptr;
	mPipelineState = nullptr;
	mCmdQueue = nullptr;

	// 未設定時は1x1x1
	mGroupX = 1;
	mGroupY = 1;
	mGroupZ = 1;
}
//--------------------------------------------------------------------------------------------------
// ~Compute
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Compute::~Compute()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 Compute::shutdown()
{
	// パイプラインステートを破棄 
	ReleasePipelineState();

	if (mFence) {
		delete mFence;
		mFence = nullptr;
	}
	if (mRootSignature) {
		delete mRootSignature;
		mRootSignature = nullptr;
	}
	if (mCmdQueue) {
		mCmdQueue->Release();
		mCmdQueue = nullptr;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// protected
//--------------------------------------------------------------------------------------------------
// CreatePipelineState
// Desc		: ID3D12PipelineStateを作成する 
// Param	: ID3D12Device*
//			: シェーダーコード 
//			: コードサイズ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Compute::CreatePipelineState(ID3D12Device *dev, const u8 *cs, const u32 size)
{
	if (!mRootSignature) {
		C62EMU_LOG_ERROR("d3d12", "root signature has not been initialized yet.");
		return (-1);
	}

	// 設定 
	D3D12_COMPUTE_PIPELINE_STATE_DESC desc = {};
	desc.pRootSignature = mRootSignature->get();
	desc.CS = {cs, size};
	desc.Flags = D3D12_PIPELINE_STATE_FLAG_NONE;

	// 作成 
	HRESULT hr = dev->CreateComputePipelineState(&desc, IID_PPV_ARGS(&mPipelineState));
	if (FAILED(hr)) {
		C62EMU_LOG_ERROR("d3d12", "failed to create compute pipeline state.");
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// ReleasePipelineState
// Desc		: ID3D12PipelineStateを破棄 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Compute::ReleasePipelineState()
{
	if (mPipelineState) {
		mPipelineState->Release();
		mPipelineState = nullptr;
	}
}
//--------------------------------------------------------------------------------------------------
// SetDispatchGroups
// Desc		: ディスパッチのグループ数を設定する 
// Param	: X  
//			: Y
//			: Z
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Compute::SetDispatchGroups(u32 x, u32 y, u32 z)
{
	mGroupX = x;
	mGroupY = y;
	mGroupZ = z;
}

}	// c62emu

