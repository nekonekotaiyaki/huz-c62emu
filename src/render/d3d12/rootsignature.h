//--------------------------------------------------------------------------------------------------
// File		: rootsignature.h
// Desc		: ルートシグネーチャー 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ROOT_SIGNATURE_H__
#define	__C62EMU_ROOT_SIGNATURE_H__

#include "common/types.h"
#include <d3d12.h>
#include <vector>

namespace c62emu {

class RootSignature {
public:
	RootSignature();
	virtual ~RootSignature();
	s32 clear();
	s32 addCBV(u32 reg, u32 space);
	s32 addSRV(u32 reg, u32 space);
	s32 addUAV(u32 reg, u32 space);
	s32 addTable(D3D12_DESCRIPTOR_RANGE_TYPE type, u32 reg, u32 num, u32 space);
	s32 build(ID3D12Device *dev, D3D12_ROOT_SIGNATURE_FLAGS flags);
	s32 shutdown();

	inline ID3D12RootSignature *get() {
		return (mSig);
	}

private:
	ID3D12RootSignature	*mSig;
	std::vector<D3D12_ROOT_PARAMETER1>	mParams;
	std::vector<std::vector<D3D12_DESCRIPTOR_RANGE1>>	mRanges;
};

}	// c62emu

#endif	// __C62EMU_ROOT_SIGNATURE_H__

