//--------------------------------------------------------------------------------------------------
// File		: icmddispatcher.h
// Desc		: コマンドディスパッチャー 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ICMD_DISPATCHER_H__
#define	__C62EMU_ICMD_DISPATCHER_H__

#include "common/types.h"
#include "interface/idevice.h"

// kind
#define	C62EMU_ICMD_DISPATCH_KIND_TO_DZBUF			(0x60)
#define	C62EMU_ICMD_DISPATCH_KIND_TO_TBUF			(0x61)
#define	C62EMU_ICMD_DISPATCH_KIND_TO_DZBUF_DZ		(0x62)
#define	C62EMU_ICMD_DISPATCH_KIND_FROM_DZBUF		(0x70)
#define	C62EMU_ICMD_DISPATCH_KIND_FROM_TBUF			(0x71)
#define	C62EMU_ICMD_DISPATCH_KIND_MTXOP_3x1_1015	(0xa3)
#define	C62EMU_ICMD_DISPATCH_KIND_MTXOP_4x4_1015	(0xa4)
#define	C62EMU_ICMD_DISPATCH_KIND_MTXOP_3x3_1015	(0xa5)
#define	C62EMU_ICMD_DISPATCH_KIND_MTXOP_4x4_187		(0xa6)
#define	C62EMU_ICMD_DISPATCH_KIND_MTXOP_3x3_187		(0xa7)
#define	C62EMU_ICMD_DISPATCH_KIND_MTXCP_DS			(0xa8)
#define	C62EMU_ICMD_DISPATCH_KIND_MTXCP_DO			(0xa9)
#define	C62EMU_ICMD_DISPATCH_KIND_MTXCP_DN			(0xaa)
#define	C62EMU_ICMD_DISPATCH_KIND_MTXCP_DR			(0xab)
#define	C62EMU_ICMD_DISPATCH_KIND_MTXCP_SR			(0xac)
#define	C62EMU_ICMD_DISPATCH_KIND_MTXCP_RS			(0xad)
#define	C62EMU_ICMD_DISPATCH_KIND_MTXCP_DL1			(0xae)
#define	C62EMU_ICMD_DISPATCH_KIND_MTXCP_DL2			(0xaf)


namespace c62emu {

class ICmdDispatcher {
public:
	ICmdDispatcher() { }
	virtual ~ICmdDispatcher() { }

	// プリミティブ（仮） 
	virtual void pushTriangle(s16 *vertices) = 0;
	virtual void pushLine(s16 *vertices) = 0;
	virtual void calcLight(s16 *normal) = 0;

	// イメージコピー 
	virtual void putImage(u8 kind, u16 *data, u16 size) = 0;
	virtual void readPixel(u8 kind, u16 x, u16 y) = 0;

	// レジスタ関連 
	virtual void writeReg(u8 option, u16 *data) = 0;
	virtual void writeRegAddr(u16 addr, u16 data) = 0;
	virtual void readReg(u8 option) = 0;
	virtual void readRegAddr(u16 addr) = 0;

	// 行列 
	virtual void matrixOp(u8 kind, s16 *m) = 0;
	virtual void matrixCopy(u8 kind) = 0;

	// その他 
	virtual void fillbuffer(u16 l, u16 t, u16 r, u16 b, u16 d, u16 z) = 0;
	virtual void vertextest(s16 *vertices, u16 num) = 0;
	virtual void syncTE() = 0;
};

}	// c62emu

#endif	// __C62EMU_ICMD_DISPATCHER_H__

