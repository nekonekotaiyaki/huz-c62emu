//--------------------------------------------------------------------------------------------------
// File		: debug_protocol.h
// Desc		: デバッガ（huzdb など）と huz の間の、通信の形。docs/debug-protocol.md と合わせる
//
// 形は、種類(1バイト)、長さ(4バイト、下位が先)、中身。DATA の中身は、PIO を流れるバイトそのもの。
// 命令の意味（"Hu" など）は、ボード上のプログラムとデバッガの取り決めで、ここは知らない
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_DEBUG_PROTOCOL_H__
#define	__C62EMU_DEBUG_PROTOCOL_H__

#define	DEBUG_HEADER_SIZE		(5)
#define	DEBUG_PAYLOAD_MAX		(65536)		// 1つの中身の上限。超えたら、相手が違うとみなして切る
#define	DEBUG_PORT_DEFAULT		(6273)

// 種類
#define	DEBUG_MSG_HELLO			(0x00)		// huz → デバッガ。つながった直後に1回。中身は DEBUG_HELLO_TEXT と版(1バイト)
#define	DEBUG_MSG_DATA			(0x01)		// 両方向。PIO のデータ
#define	DEBUG_MSG_BREAK			(0x02)		// デバッガ → huz。ボード上のプログラムを止める（NMI）。中身なし
#define	DEBUG_MSG_RESET			(0x03)		// デバッガ → huz はリセットの要求。huz → デバッガはリセットの完了。中身なし
#define	DEBUG_MSG_RUN			(0x04)		// デバッガ → huz。次に送る DATA で、プログラムが動き始める。中身なし

#define	DEBUG_HELLO_TEXT		"HUZDBG"
#define	DEBUG_VERSION			(2)

#endif	// __C62EMU_DEBUG_PROTOCOL_H__
