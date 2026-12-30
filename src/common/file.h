//--------------------------------------------------------------------------------------------------
// File		: file.h
// Desc		: UTF-8 のパスでファイルを開く 
//			: 設定ファイルは UTF-8 だが、Windows の fopen は、パスを今の文字コード（日本語版は Shift-JIS）として読む。
//			: そのまま渡すと、日本語の名前のファイルが開けないので、ここを通す 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_FILE_H__
#define	__C62EMU_FILE_H__

#include <stdio.h>
#include <string>

namespace c62emu {

// パスは UTF-8。UTF-8 として読めないものは、今の文字コードとして開く 
FILE *fileOpen(const char *path, const char *mode);

// 今の文字コードの文字列を、UTF-8 にする。UTF-8 として読めるものは、そのまま返す 
std::string fileToUtf8(const std::string &text);

}	// c62emu

#endif	// __C62EMU_FILE_H__

