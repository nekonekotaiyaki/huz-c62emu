//--------------------------------------------------------------------------------------------------
// File		: aur_frameprocess.h
// Desc		: Aurora フレームプロセス シェーダーグルー 
//			: PEのバッファプロセス。Frame Buffer 0/1、Z buffer、PE_PROCESSのキューを持つ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_AUR_FRAMEPROCESS_H__
#define	__C62EMU_AUR_FRAMEPROCESS_H__

#include "common/types.h"
#include "render/d3d12/d3d12_graphics.h"
#include "render/d3d12/computebuffer.h"
#include "render/d3d12/constantbuffer.h"
#include "videotransfer.h"
#include <vector>

// 解像度 
#define	AUR_BUFF_W				(256)
#define	AUR_BUFF_H				(256)

// PE_PROCESSのキューの大きさ。ビデオ転送（1画面）までに溜まる数より十分多くしておく 
#define	AUR_QUEUE_MAX			(8192)

// 三角形が使えない数。クリアのために空けておく 
#define	AUR_QUEUE_RESERVE		(16)

// PE frame control registerのBSL（Buffer select）
#define	AUR_FC_BSL_BUFFER0		(0)			// Buffer 0をfrontにする
#define	AUR_FC_BSL_BUFFER1		(1)			// Buffer 1をfrontにする
#define	AUR_FC_BSL_SWAP			(2)			// frontとbackを入れ替える
#define	AUR_FC_BSL_NONE			(3)			// 切替えをしない

namespace c62emu {

class AurFrameProcess {
public:
	enum {
		PE_PROCESS_TRIANGLE = 0,
		PE_PROCESS_CLEAR = 1,
		PE_PROCESS_INVALIDATE = 2	// PVLDを全画素「未描画」にする（Hidden clear）
	};

	// TEが作ったセットアップ済み三角形 
	// シェーダー（AurFrameProcess.csh）のTRIANGLEと同じ並び。72バイト
	struct TRIANGLE {
		struct POINT {
			s32 dx, dy;	// デバイス座標 
			s32 z;
			u16 c;
			u16 light;	// ライトによる明るさの倍率（1.0.15）。C62EMU_AUR_LIGHT_NONEはライトなし
		} p[3];
		s32 minX, minY;	// バウンディングボックス（クリップ後） 
		s32 maxX, maxY;
		u32	area;		// 三角形の面積（クリップ前）
		u32	pixels;		// 描画される画素数見積もり（クリップ後）
	};

	// PEがバッファに対して順に行う処理 
	// シェーダーのPE_PROCESSと同じ並び。120バイト
	struct PE_PROCESS {
		u32	kind;			// PE_PROCESS_TRIANGLE / PE_PROCESS_CLEAR 
		u32	buffer;			// 描き込み先のバッファ（積んだ時点のback）
		u32	mask;			// TRIANGLEはPE mask register、CLEARはPE clear mask register（16bit）
		u32	peTarget;		// TRIANGLEのとき。PE target register（積んだ時点の値）
		u32	peControl;		// TRIANGLEのとき。PE control register（積んだ時点の値）
		u32	dpctl;			// TRIANGLEのとき。Display control register（積んだ時点の値）
		u32	icMask;			// TRIANGLEのとき。PE I-C mask register（積んだ時点の値）
		u32	teControl;		// TRIANGLEのとき。TE control register（積んだ時点の値）
		u32	meshPattern;	// TRIANGLEのとき。TE mesh pattern register（積んだ時点の値）
		u32	clearColor;		// CLEARのとき。PE clear color value register（16bit）
		u32	clearZ;			// TRIANGLE（Hidden clear中のZ比較）とCLEAR。PE clear Z value register（16bit）
		u32	flashIc;		// TRIANGLEのとき。PE flash IC value register（積んだ時点の値）
		TRIANGLE	tri;	// TRIANGLEのとき 
	};

	AurFrameProcess(GraphicsContext *gfxContext);
	virtual ~AurFrameProcess();
	
	s32 init(ID3D12Device *dev);
	s32 shutdown();

	// 処理を積む 
	bool pushTriangle(
		const TRIANGLE *tri,
		u16 peMask,
		u16 peTarget,
		u16 peControl,
		u16 peClearZ,
		u16 dpctl,
		u16 icMask,
		u16 teControl,
		u16 meshPattern,
		u16 flashIc);
	void swap(u32 bsl, bool clear, u16 clearColor, u16 clearMask, u16 clearZ, bool hidden);

	// 積んだ処理をGPUへ送る。draw()の前に1回呼ぶ 
	s32 upload();
	s32 draw(u32 first, u32 count, bool wide);

	inline void clearQueue() {
		mQueue.clear();
	}

	inline u32 queued() {
		return ((u32)mQueue.size());
	}
	inline u32 front() {
		return (mFrameBack ^ 1);
	}
	inline u32 back() {
		return (mFrameBack);
	}

	inline ComputeBuffer *buff(s32 index) {
		return (mFrameBuff[index]);
	}
	inline ComputeBuffer *zbuff() {
		return (mZBuff);
	}
	inline ComputeBuffer *processBuff() {
		return (mProcessBuff);
	}
	inline ConstantBuffer *control() {
		return (mCtl);
	}

private:
	s32 InitBuffers(ID3D12Device *dev);

	// 描画コンピュート本体 
	class Processor : public VideoTransfer {
	public:
		Processor(GraphicsContext *gfxContext, AurFrameProcess *owner);
		virtual ~Processor();
	protected:
		virtual void BuildTables(RootSignature *rootSig) override;
		virtual void BindResources(ID3D12GraphicsCommandList *list) override;
		virtual void BarrierResources(CommandContext *cmd) override;
	private:
		AurFrameProcess	*mOwner;
	};

	// 定数バッファ 
	struct CONTROL {
		u32	first;
		u32 count;
		u32	wide;
		u32	padding;
	};
	GraphicsContext	*mGfxContext;
	Processor		*mCompute;
	ComputeBuffer	*mFrameBuff[2];	
	ComputeBuffer	*mZBuff;	
	ComputeBuffer	*mProcessBuff;	
	ConstantBuffer	*mCtl;
	u32	mFrameBack;					// 描き込み先のバッファ。frontはその反対 
	std::vector<PE_PROCESS>	mQueue;
};
}	// c62emu

#endif	// __C62EMU_AUR_FRAMEPRCESS_H__
		
