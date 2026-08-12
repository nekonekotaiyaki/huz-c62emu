//--------------------------------------------------------------------------------------------------
// File		: gpubuffer.h
// Desc		: GPU用のバッファ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_GPU_BUFFER_H__
#define	__C62EMU_GPU_BUFFER_H__

#include "common/types.h"
#include <d3d12.h>

namespace c62emu {

class GpuBuffer {
public:
	GpuBuffer();
	virtual ~GpuBuffer();
	s32 init(ID3D12Device *dev, D3D12_RESOURCE_DESC *desc, D3D12_RESOURCE_STATES state);
	s32 shutdown();

	inline ID3D12Resource *resource() {
		return (mRes);
	}
	inline D3D12_RESOURCE_STATES state() {
		return (mState);
	}
	inline D3D12_RESOURCE_STATES initialState() {
		return (D3D12_RESOURCE_STATE_COMMON);
	}

private:
	ID3D12Resource	*mRes;
	D3D12_RESOURCE_STATES	mState;
};

}	// c62emu

#endif	// __C62EMU_GPU_BUFFER_H__
