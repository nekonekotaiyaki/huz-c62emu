//--------------------------------------------------------------------------------------------------
// File		: pipelinestate.h
// Desc		: パイプラインステート 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_PIPELINE_STATE_H__
#define	__C62EMU_PIPELINE_STATE_H__

#include "common/types.h"
#include <d3d12.h>

namespace c62emu {

class PipelineState {
public:
	PipelineState();
	virtual ~PipelineState();
	s32 build(ID3D12Device *dev);
	s32 shutdown();
	s32 reset();

	inline ID3D12PipelineState *get() {
		return (mState);
	}

	inline void setRootSignature(ID3D12RootSignature *signature) {
		mDesc.pRootSignature = signature;
	}
	inline void setVS(const void *vs, u32 size) {
		mDesc.VS = {vs, size};
	}
	inline void setPS(const void *ps, u32 size) {
		mDesc.PS = {ps, size};
	}
	inline void setDS(const void *ds, u32 size) {
		mDesc.DS = {ds, size};
	}
	inline void setHS(const void *hs, u32 size) {
		mDesc.HS = {hs, size};
	}
	inline void setGS(const void *gs, u32 size) {
		mDesc.GS = {gs, size};
	}
	inline void setStreamOutputDesc(D3D12_STREAM_OUTPUT_DESC desc) {
		mDesc.StreamOutput = desc;
	}
	inline void setBlendState(D3D12_BLEND_DESC desc) {
		mDesc.BlendState = desc;
	}
	inline void setBllendEnabled(bool f) {
		for (s32 i = 0; i < D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i) {
			mDesc.BlendState.RenderTarget[i].BlendEnable = f;
		}
	}
	inline void setBlendColor(D3D12_BLEND_OP op, D3D12_BLEND src, D3D12_BLEND dest) {
		for (s32 i = 0; i < D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i) {
			mDesc.BlendState.RenderTarget[i].BlendOp = op;
			mDesc.BlendState.RenderTarget[i].SrcBlend = src;
			mDesc.BlendState.RenderTarget[i].DestBlend = dest;
		}
	}
	inline void setBlendAlpha(D3D12_BLEND_OP op, D3D12_BLEND src, D3D12_BLEND dest) {
		for (s32 i = 0; i < D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i) {
			mDesc.BlendState.RenderTarget[i].BlendOpAlpha = op;
			mDesc.BlendState.RenderTarget[i].SrcBlendAlpha = src;
			mDesc.BlendState.RenderTarget[i].DestBlendAlpha = dest;
		}
	}
	inline void setRasterizerState(D3D12_RASTERIZER_DESC desc) {
		mDesc.RasterizerState = desc;
	}
	inline void setFillMode(D3D12_FILL_MODE fill) {
		mDesc.RasterizerState.FillMode = fill;
	}
	inline void setCullMode(D3D12_CULL_MODE cull) {
		mDesc.RasterizerState.CullMode = cull;
	}
	inline void setFrontCounterClockwise(bool f) {
		mDesc.RasterizerState.FrontCounterClockwise = f;
	}
	inline void setMultisampleEnabled(bool f) {
		mDesc.RasterizerState.MultisampleEnable = f;
	}
	inline void setAntialiasedLineEnabled(bool f) {
		mDesc.RasterizerState.AntialiasedLineEnable = f;
	}
	inline void setDepthStencilDesc(D3D12_DEPTH_STENCIL_DESC desc) {
		mDesc.DepthStencilState = desc;
	}
	inline void setStencilEnabled(bool f) {
		mDesc.DepthStencilState.StencilEnable = f;
	}
	inline void setStencilFunc(D3D12_COMPARISON_FUNC func) {
		mDesc.DepthStencilState.FrontFace.StencilFunc = func;
		mDesc.DepthStencilState.BackFace.StencilFunc = func;
	}
	inline void setStencilFailOp(D3D12_STENCIL_OP op) {
		mDesc.DepthStencilState.FrontFace.StencilFailOp = op;
		mDesc.DepthStencilState.BackFace.StencilFailOp = op;
	}
	inline void setStencilDepthFailOp(D3D12_STENCIL_OP op) {
		mDesc.DepthStencilState.FrontFace.StencilDepthFailOp = op;
		mDesc.DepthStencilState.BackFace.StencilDepthFailOp = op;
	}
	inline void setStenciPassOp(D3D12_STENCIL_OP op) {
		mDesc.DepthStencilState.FrontFace.StencilPassOp = op;
		mDesc.DepthStencilState.BackFace.StencilPassOp = op;
	}
	inline void setDepthEnabled(bool f) {
		mDesc.DepthStencilState.DepthEnable = f;
	}
	inline void setDepthFunc(D3D12_COMPARISON_FUNC func) {
		mDesc.DepthStencilState.DepthFunc = func;
	}
	inline void setDepthWriteMask(D3D12_DEPTH_WRITE_MASK mask) {
		mDesc.DepthStencilState.DepthWriteMask = mask;
	}
	inline void setInputLayout(const D3D12_INPUT_ELEMENT_DESC *elem, u32 num) {
		mDesc.InputLayout = {elem, num};
	}
	inline void setStripCutValue(D3D12_INDEX_BUFFER_STRIP_CUT_VALUE value) {
		mDesc.IBStripCutValue = value;
	}
	inline void setPrimitiveTopology(D3D12_PRIMITIVE_TOPOLOGY_TYPE type) {
		mDesc.PrimitiveTopologyType = type;
	}
	inline void setRTVFormat(DXGI_FORMAT format) {
		mDesc.NumRenderTargets = 1;
		mDesc.RTVFormats[0] = format;
	}
	inline void setDSVFormat(DXGI_FORMAT format) {
		mDesc.DSVFormat = format;
	}
	inline void setSampleDesc(u32 count, u32 quality) {
		mDesc.SampleDesc.Count = count;
		mDesc.SampleDesc.Quality = quality;
	}

private:
	void ResetDesc();

	ID3D12PipelineState	*mState;
	D3D12_GRAPHICS_PIPELINE_STATE_DESC	mDesc;
};

}	// c62emu

#endif	// __C62EMU_PIPELINE_STATE_H__

