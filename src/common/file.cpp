//--------------------------------------------------------------------------------------------------
// File		: file.cpp
// Desc		: UTF-8 のパスでファイルを開く 
//--------------------------------------------------------------------------------------------------
#include "file.h"
#ifdef _WIN32
#include <windows.h>
#endif

namespace c62emu {

#ifdef _WIN32
//--------------------------------------------------------------------------------------------------
// ToWide
// Desc		: UTF-16 に変換する 
// Param	: 文字列 
//			: 元の文字コード 
//			: 変換できない文字があれば失敗にするフラグ（MB_ERR_INVALID_CHARS か 0） 
//			: 出力先 
// Return	: 成功なら true 
//--------------------------------------------------------------------------------------------------
static bool ToWide(const char *text, UINT code, DWORD flags, std::wstring *wide)
{
	int size = MultiByteToWideChar(code, flags, text, -1, nullptr, 0);
	if (size <= 0) {
		return (false);
	}
	wide->resize(size);
	MultiByteToWideChar(code, flags, text, -1, &(*wide)[0], size);
	wide->resize(size - 1);		// 終わりの 0 を除く 
	return (true);
}
#endif
//--------------------------------------------------------------------------------------------------
// fileOpen
// Desc		: ファイルを開く。使い方と、失敗したときの errno は、fopen と同じ 
// Param	: パス（UTF-8） 
//			: モード 
// Return	: ファイル。失敗なら nullptr 
//--------------------------------------------------------------------------------------------------
FILE *fileOpen(const char *path, const char *mode)
{
#ifdef _WIN32
	std::wstring widePath;
	std::wstring wideMode;
	if (ToWide(path, CP_UTF8, MB_ERR_INVALID_CHARS, &widePath) && ToWide(mode, CP_UTF8, 0, &wideMode)) {
		return (_wfopen(widePath.c_str(), wideMode.c_str()));
	}
#endif
	return (fopen(path, mode));
}
//--------------------------------------------------------------------------------------------------
// fileToUtf8
// Desc		: 今の文字コードの文字列を、UTF-8 にする 
// Param	: 文字列 
// Return	: UTF-8 の文字列。もう UTF-8 か、変換できないなら、そのまま 
//--------------------------------------------------------------------------------------------------
std::string fileToUtf8(const std::string &text)
{
#ifdef _WIN32
	std::wstring wide;
	if (ToWide(text.c_str(), CP_UTF8, MB_ERR_INVALID_CHARS, &wide) || !ToWide(text.c_str(), CP_ACP, 0, &wide)) {
		return (text);
	}
	int size = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), (int)wide.size(), nullptr, 0, nullptr, nullptr);
	std::string utf8(size, 0);
	WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), (int)wide.size(), &utf8[0], size, nullptr, nullptr);
	return (utf8);
#else
	return (text);
#endif
}

}	// c62emu

