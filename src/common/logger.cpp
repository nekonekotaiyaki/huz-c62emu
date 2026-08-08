//--------------------------------------------------------------------------------------------------
// File		: logger.cpp
// Desc		: ログユーティリティ 
//--------------------------------------------------------------------------------------------------
#include "logger.h"
#include <string.h>

#define	DEFAULT_LOG_PATH	"c62emu.log"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// getInstance
// Desc		: シングルトン 
// Return	: なし 
// Return	: インスタンス 
//--------------------------------------------------------------------------------------------------
Logger *Logger::getInstance()
{
	static Logger inst;
	return (&inst);
}

//--------------------------------------------------------------------------------------------------
// Logger
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Logger::Logger()
{
	init(C62EMU_LOG_LEVEL_INFO, C62EMU_LOG_OUTPUT_STDOUT, nullptr);
}
//--------------------------------------------------------------------------------------------------
// ~Logger
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Logger::~Logger()
{
	CloseFile();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化を行う 
// Param	: ログレベル 
//			: ログ出力 
//			: ログファイルパス 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Logger::init(s32 lv, s32 output, const char *filePath=nullptr)
{
	CloseFile();

	// セット 
	setLevel(lv);
	setOutput(output);

	// ファイルを開く 
	if (mOutput & C62EMU_LOG_OUTPUT_FILE) {
		char path[256];
		if (filePath) {
			strcpy(path, filePath);
		}
		else {
			strcpy(path, DEFAULT_LOG_PATH);
		}

		// 開く
		mFile = fopen(path, "w");
		if (!mFile) {
			fprintf(stderr, "log file cannot open: %s\n", filePath);
			mOutput &= ~C62EMU_LOG_OUTPUT_FILE;
			return (-1);
		}
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// print
// Desc		: ログ出力 
// Param	: レベル 
//			: カテゴリー 
//			: フォーマット 
//			: 引数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Logger::print(s32 lv, const char *category, const char *fmt, ...)
{
	if (lv < mLevel) {
		return;
	}

	va_list args;
	va_start(args, fmt);
	VPrint(lv, category, fmt, args);
	va_end(args);
}

//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// CloseFile
// Desc		: ログファイルを閉じる 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Logger::CloseFile()
{
	if (mFile) {
		fclose(mFile);
		mFile = nullptr;
	}
}
//--------------------------------------------------------------------------------------------------
// VPrint
// Desc		: 引数を展開 
// Param	: レベル 
//			: カテゴリー 
//			: フォーマット 
//			: 引数リスト 
// Return	: なし  
//--------------------------------------------------------------------------------------------------
void Logger::VPrint(s32 lv, const char *category, const char *fmt, va_list args)
{
	va_list argsCopy;

	// 標準出力 
	if (mOutput & C62EMU_LOG_OUTPUT_STDOUT) {
		va_copy(argsCopy, args);
		fprintf(stdout, "[%s][%s] ", LevelStr(lv), category);
		vfprintf(stdout, fmt, argsCopy);
		fprintf(stdout, "\n");
		va_end(argsCopy);
	}

	// 書き出し 
	if (mOutput & C62EMU_LOG_OUTPUT_FILE) {
		va_copy(argsCopy, args);
		fprintf(mFile, "[%s][%s] ", LevelStr(lv), category);
		vfprintf(mFile, fmt, argsCopy);
		fprintf(mFile, "\n");
		va_end(argsCopy);
		fflush(mFile);
	}
}
//--------------------------------------------------------------------------------------------------
// LevelStr
// Desc		: レベルを文字列で返す 
// Param	: レベル 
// Return	: 文字列 
//--------------------------------------------------------------------------------------------------
const char *Logger::LevelStr(s32 lv)
{
	switch (lv) {
	case C62EMU_LOG_LEVEL_TRACE: return ("Trace");
	case C62EMU_LOG_LEVEL_DEBUG: return ("Debug");
	case C62EMU_LOG_LEVEL_INFO: return ("Info");
	case C62EMU_LOG_LEVEL_WARN: return ("Warn");
	case C62EMU_LOG_LEVEL_ERROR: return ("Error");
	}
	return ("?????");
}

}	// c62emu
