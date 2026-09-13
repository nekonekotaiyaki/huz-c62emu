//--------------------------------------------------------------------------------------------------
// File		: pipelinestate.cpp
// Desc		: パイプラインステート 
//--------------------------------------------------------------------------------------------------
#include "pipelinestate.h"
#include "common/logger.h"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// PipelineState
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
PipelineState::PipelineState()
{
	mState = nullptr;
	mDesc = {};	// 0クリア	

	// いくつかは固定 
	mDesc.Flags = D3D12_PIPELINE_STATE_FLAG_NONE;
	mDesc.CachedPSO = {nullptr, 0};
	mDesc.NodeMask = 0;
	mDesc.SampleMask = UINT_MAX;
	mDesc.IBStripCutValue = D3D12_INDEX_BUFFER_STRIP_CUT_VALUE_DISABLED;
	mDesc.SampleDesc.Count = 1;
	mDesc.SampleDesc.Quality = 0;
	mDesc.NumRenderTargets = 1;

	// 初期値 
	ResetDesc();
}
//--------------------------------------------------------------------------------------------------
// ~PipelineState
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
PipelineState::~PipelineState()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// build
// Desc		: ID3D12PipelineStateを生成する 
// Param	: ID3D12Device*
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 PipelineState::build(ID3D12Device *dev)
{
	HRESULT hr = dev->CreateGraphicsPipelineState(&mDesc, IID_PPV_ARGS(&mState));
	if (FAILED(hr)) {
		C62EMU_LOG_ERROR("d3d12", "failed to create graphics pipeline state.: 0x%x", hr);
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄する 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 PipelineState::shutdown()
{
	if (mState) {
		mState->Release();
		mState = nullptr;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: パラメータをデフォルトに戻す。（破棄される） 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 PipelineState::reset()
{
	shutdown();
	ResetDesc();
	return (0);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// ResetDesc
// Desc		: パラメータをリセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PipelineState::ResetDesc()
{
	setRootSignature(nullptr);
	setVS(nullptr, 0);
	setPS(nullptr, 0);
	setDS(nullptr, 0);
	setHS(nullptr, 0);
	setGS(nullptr, 0);
	setInputLayout(nullptr, 0);
	setPrimitiveTopology(D3D12_PRIMITIVE_TOPOLOGY_TYPE_UNDEFINED);
	setRTVFormat(DXGI_FORMAT_UNKNOWN);
	setDSVFormat(DXGI_FORMAT_UNKNOWN);

	// ブレンドステートのデフォルト値 
	{
		D3D12_RENDER_TARGET_BLEND_DESC defaultRenderTargetBlendDesc = {};
		defaultRenderTargetBlendDesc.BlendEnable = FALSE;
		defaultRenderTargetBlendDesc.LogicOpEnable = FALSE;
		defaultRenderTargetBlendDesc.SrcBlend = D3D12_BLEND_ONE;
		defaultRenderTargetBlendDesc.DestBlend = D3D12_BLEND_ZERO;
		defaultRenderTargetBlendDesc.BlendOp = D3D12_BLEND_OP_ADD;
		defaultRenderTargetBlendDesc.SrcBlendAlpha = D3D12_BLEND_ONE;
		defaultRenderTargetBlendDesc.DestBlendAlpha = D3D12_BLEND_ZERO;
		defaultRenderTargetBlendDesc.BlendOpAlpha = D3D12_BLEND_OP_ADD;
		defaultRenderTargetBlendDesc.LogicOp = D3D12_LOGIC_OP_NOOP;
		defaultRenderTargetBlendDesc.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

		D3D12_BLEND_DESC desc = {};
		desc.AlphaToCoverageEnable = FALSE;
		desc.IndependentBlendEnable = FALSE;
		for (s32 i = 0; i < D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i) {
			desc.RenderTarget[i] = defaultRenderTargetBlendDesc;
		}
		setBlendState(desc);
	}

	// ラスタライザステートのデフォルト値 
	{
		D3D12_RASTERIZER_DESC desc = {};
		desc.FillMode = D3D12_FILL_MODE_SOLID;
		desc.CullMode = D3D12_CULL_MODE_BACK;
		desc.FrontCounterClockwise = FALSE;
		desc.DepthBias = D3D12_DEFAULT_DEPTH_BIAS;
		desc.DepthBiasClamp = D3D12_DEFAULT_DEPTH_BIAS_CLAMP;
		desc.SlopeScaledDepthBias = D3D12_DEFAULT_SLOPE_SCALED_DEPTH_BIAS;
		desc.DepthClipEnable = TRUE;
		desc.MultisampleEnable = FALSE;
		desc.AntialiasedLineEnable = FALSE;
		desc.ForcedSampleCount = 0;
		desc.ConservativeRaster = D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF;
		setRasterizerState(desc);
	}

	// デプスステンシルステートのデフォルト値 
	{
		D3D12_DEPTH_STENCILOP_DESC stencilOp = {};
		stencilOp.StencilFailOp = D3D12_STENCIL_OP_KEEP;
		stencilOp.StencilDepthFailOp = D3D12_STENCIL_OP_KEEP;
		stencilOp.StencilPassOp = D3D12_STENCIL_OP_KEEP;
		stencilOp.StencilFunc = D3D12_COMPARISON_FUNC_ALWAYS;

		D3D12_DEPTH_STENCIL_DESC desc = {};
		desc.DepthEnable = FALSE;
		desc.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
		desc.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS;
		desc.StencilEnable = FALSE;
		desc.StencilReadMask = D3D12_DEFAULT_STENCIL_READ_MASK;
		desc.StencilWriteMask = D3D12_DEFAULT_STENCIL_WRITE_MASK;
		desc.FrontFace = stencilOp;
		desc.BackFace = stencilOp;
		setDepthStencilDesc(desc);
	}
}

}	// c62emu

