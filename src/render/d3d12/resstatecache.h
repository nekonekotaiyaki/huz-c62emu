//--------------------------------------------------------------------------------------------------
// File		: resstatecache.h
// Desc		: リソースステートキャッシュ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_RESOURCE_STATE_CACHE_H__
#define	__C62EMU_RESOURCE_STATE_CACHE_H__

#include "common/types.h"
#include <d3d12.h>
#include <map>

namespace c62emu {

class ResourceStateCache {
public:
	ResourceStateCache() { }
	virtual ~ResourceStateCache() { }

	inline bool exists(ID3D12Resource *res) {
		return (mMap.find(res) != mMap.end());
	}
	inline void set(ID3D12Resource *res, D3D12_RESOURCE_STATES state) {
		mMap[res] = state;
	}
	inline D3D12_RESOURCE_STATES state(ID3D12Resource *res) {
		return (exists(res) ? mMap[res] : D3D12_RESOURCE_STATE_COMMON);
	}

private:
	std::map<ID3D12Resource*, D3D12_RESOURCE_STATES> mMap;
};

}	// c62emu

#endif	// __C62EMU_RESOURCE_STATE_CACHE_H__
