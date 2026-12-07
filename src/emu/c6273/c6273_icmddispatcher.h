//--------------------------------------------------------------------------------------------------
// File		: c6273_icmddispatcher.h
// Desc		: コマンドディスパッチャー 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_ICMDDISPATCHER_H__
#define	__C62EMU_C6273_ICMDDISPATCHER_H__

#include "common/types.h"
#include "interface/idevice.h"

// kind
#define	C6273_ICMD_DISPATCH_KIND_TO_DZBUF			(0x60)
#define	C6273_ICMD_DISPATCH_KIND_TO_TBUF			(0x61)
#define	C6273_ICMD_DISPATCH_KIND_TO_DZBUF_DZ		(0x62)
#define	C6273_ICMD_DISPATCH_KIND_FROM_DZBUF		(0x70)
#define	C6273_ICMD_DISPATCH_KIND_FROM_TBUF			(0x71)
#define	C6273_ICMD_DISPATCH_KIND_MTXOP_3x1_1015	(0xa3)
#define	C6273_ICMD_DISPATCH_KIND_MTXOP_4x4_1015	(0xa4)
#define	C6273_ICMD_DISPATCH_KIND_MTXOP_3x3_1015	(0xa5)
#define	C6273_ICMD_DISPATCH_KIND_MTXOP_4x4_187		(0xa6)
#define	C6273_ICMD_DISPATCH_KIND_MTXOP_3x3_187		(0xa7)
#define	C6273_ICMD_DISPATCH_KIND_MTXCP_DS			(0xa8)
#define	C6273_ICMD_DISPATCH_KIND_MTXCP_DO			(0xa9)
#define	C6273_ICMD_DISPATCH_KIND_MTXCP_DN			(0xaa)
#define	C6273_ICMD_DISPATCH_KIND_MTXCP_DR			(0xab)
#define	C6273_ICMD_DISPATCH_KIND_MTXCP_SR			(0xac)
#define	C6273_ICMD_DISPATCH_KIND_MTXCP_RS			(0xad)
#define	C6273_ICMD_DISPATCH_KIND_MTXCP_DL1			(0xae)
#define	C6273_ICMD_DISPATCH_KIND_MTXCP_DL2			(0xaf)


namespace c62emu {
namespace c6273 {

class ICmdDispatcher {
public:
	ICmdDispatcher() { }
	virtual ~ICmdDispatcher() { }

	// トライアングルストリップ 
	virtual void pushStripV(u16 *cmd, u8 index) = 0;	// 0x0
	virtual void pushStripVG(u16 *cmd, u8 index) = 0;	// 0x1
	virtual void pushStripVF(u16 *cmd, u8 index) = 0;	// 0x2
	virtual void pushStripT(u16 *cmd, u8 index) = 0;	// 0x4
	virtual void pushStripTG(u16 *cmd, u8 index) = 0;	// 0x5
	virtual void pushStripTF(u16 *cmd, u8 index) = 0;	// 0x6
	virtual void pushStripD(u16 *cmd, u8 index) = 0;	// 0x8
	virtual void pushStripDG(u16 *cmd, u8 index) = 0;	// 0x9
	virtual void pushStripDF(u16 *cmd, u8 index) = 0;	// 0xa

	// トライアングルリスト  
	virtual void pushTriangleV(u16 *cmd) = 0;			// 0x0
	virtual void pushTriangleVG(u16 *cmd) = 0;			// 0x1
	virtual void pushTriangleVF(u16 *cmd) = 0;			// 0x2
	virtual void pushTriangleT(u16 *cmd) = 0;			// 0x4
	virtual void pushTriangleTG(u16 *cmd) = 0;			// 0x5
	virtual void pushTriangleTF(u16 *cmd) = 0;			// 0x6
	virtual void pushTriangleD(u16 *cmd) = 0;			// 0x8
	virtual void pushTriangleDG(u16 *cmd) = 0;			// 0x9
	virtual void pushTriangleDF(u16 *cmd) = 0;			// 0xa

	// ポリライン。optionは、コマンドのオプション（0x0=頂点カラー、0x1=頂点カラー+頂点法線、0x2=面カラー+面法線、
	virtual void pushPolyline(u8 option, u16 *cmd, u8 index) = 0;

	// ラインリスト。optionはポリラインと同じ。cmdは線分1本分のワード。
	virtual void pushLine(u8 option, u16 *cmd) = 0;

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

	// Overlay LUT（opcode 0xe、0xf）。indexは1〜3 
	virtual void writeLut(u8 index, u16 data) = 0;
	virtual void readLut(u8 index) = 0;

	// その他 
	virtual void fillbuffer(u16 l, u16 t, u16 r, u16 b, u16 d, u16 z) = 0;
	virtual void vertextest(s16 *vertices, u16 num) = 0;
	virtual void syncTE() = 0;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_ICMDDISPATCHER_H__

