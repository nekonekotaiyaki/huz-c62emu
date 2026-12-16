//--------------------------------------------------------------------------------------------------
// File		: iregport.h
// Desc		: バスにつなぐ、レジスタ番号で受けるデバイスの口
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IREGPORT_H__
#define	__C62EMU_IREGPORT_H__

#include "common/types.h"

namespace c62emu {

// レジスタ番号でアクセスされるデバイス（HuC6230、HuC6271、HuC6273、割り込みコントローラなど）の口。
// デバイスはアドレスを知らない。バスがアドレスを変換して、デバイスごとに決めたレジスタ番号で呼ぶ。
// 値は16ビットで受け渡す。8ビット幅のデバイスは、下位8ビットだけを使う。
// 書き込みだけ、読み出しだけのレジスタを持つデバイスは、使うほうだけ実装する（もう片方は0、無視）
class IRegPort {
public:
	IRegPort() { }
	virtual ~IRegPort() { }
	virtual u16 readReg(u32 no) { (void)no; return (0); }
	virtual void writeReg(u32 no, u16 data) { (void)no; (void)data; }
};

}	// c62emu

#endif	// __C62EMU_IREGPORT_H__
