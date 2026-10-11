//--------------------------------------------------------------------------------------------------
// File		: compute_videoout.h
// Desc		: ビデオアウト用のコンピュートクラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_COMPUTE_VIDEOOUT_H__
#define	__C62EMU_COMPUTE_VIDEOOUT_H__

#include "common/types.h"
#include "gfxctx.h"
#include "compute.h"
#include "texture2d.h"
#include "constantbuffer.h"

namespace c62emu {

class ComputeVideoOut : public Compute {
public:
	struct INIT_PARAM {
		u32 w;
		u32 h;
		u32	groupX;
		u32	groupY;
		u32	groupZ;
	};

	ComputeVideoOut(GraphicsContext *gfxContext);
	virtual ~ComputeVideoOut();
	virtual s32 init(ID3D12Device *dev, const u8 *cs, u32 csSize, void *param) override;
	virtual s32 shutdown() override;
	virtual s32 dispatch() override;

	inline Texture2D *texture() {
		return (mTexture);
	}

protected:
	virtual void BuildAdditionalTables(RootSignature *rootSig) { }
	virtual void BindAdditionalResources(ID3D12GraphicsCommandList *list) { }

private:
	Texture2D		*mTexture;
	ConstantBuffer	*mConstantBuff;
	u32	mCount;
};

}	// c62emu

#endif	// __C62EMU_COMPUTE_VIDEOOUT_H__

