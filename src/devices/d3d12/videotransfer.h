//--------------------------------------------------------------------------------------------------
// File		: videotransfer.h
// Desc		: VCEへのデータ転送クラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_VIDEO_TRANSFER_H__
#define	__C62EMU_VIDEO_TRANSFER_H__

#include "common/types.h"
#include "render/d3d12/gfxctx.h"
#include "render/d3d12/compute.h"

namespace c62emu {

class VideoTransfer : public Compute {
public:
	struct INIT_PARAM {
		u32	groupX;
		u32	groupY;
		u32	groupZ;
	};

	VideoTransfer(GraphicsContext *gfxContext);
	virtual ~VideoTransfer();
	virtual s32 init(ID3D12Device *dev, const u8 *cs, u32 csSize, void *param) override;
	virtual s32 shutdown() override;
	virtual s32 dispatch() override;

	s32 dispatchSync();
	s32 sync();

	// 待たない完了確認。dispatch()のあとにsignal()し、isDone()をポーリングする 
	s32 signal();
	bool isDone();

protected:
	virtual void BuildTables(RootSignature *rootSig) = 0;
	virtual void BindResources(ID3D12GraphicsCommandList *list) = 0;
	virtual void BarrierResources(CommandContext *cmd) { }
};

}	// c62emu

#endif	// __C62EMU_VIDEO_TRANSFER_H__

