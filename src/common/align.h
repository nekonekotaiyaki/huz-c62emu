//--------------------------------------------------------------------------------------------------
// File		: align.h
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ALIGN_H__
#define	__C62EMU_ALIGN_H__

// アライン用 
#define	C62EMU_ALIGN_256(v)			(((v) + 255) & ~255)
#define	C62EMU_ALIGN_128(v)			(((v) + 127) & ~127)
#define	C62EMU_ALIGN_64(v)			(((v) + 63) & ~63)
#define	C62EMU_ALIGN_32(v)			(((v) + 31) & ~31)
#define	C62EMU_ALIGN_16(v)			(((v) + 15) & ~15)
#define	C62EMU_ALIGN_8(v)			(((v) + 7) & ~7)
#define	C62EMU_ALIGN_4(v)			(((v) + 3) & ~3)
#define	C62EMU_ALIGN_2(v)			(((v) + 1) & ~1)


#endif	// __C62EMU_ALIGN_H__

