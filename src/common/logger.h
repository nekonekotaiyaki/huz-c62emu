//--------------------------------------------------------------------------------------------------
// File		: logger.h
// Desc		: ロガー 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_LOGGER_H__
#define	__C62EMU_LOGGER_H__

#include "types.h"
#include <stdio.h>
#include <stdarg.h>

// ログレベル 
#define	C62EMU_LOG_LEVEL_TRACE		(0)
#define	C62EMU_LOG_LEVEL_DEBUG		(1)
#define	C62EMU_LOG_LEVEL_INFO		(2)
#define	C62EMU_LOG_LEVEL_WARN		(3)
#define	C62EMU_LOG_LEVEL_ERROR		(4)

// ログ出力 
#define	C62EMU_LOG_OUTPUT_STDOUT	(1 << 0)
#define	C62EMU_LOG_OUTPUT_FILE		(1 << 1)
#define	C62EMU_LOG_OUTPUT_BOTH		(C62EMU_LOG_OUTPUT_STDOUT | C62EMU_LOG_OUTPUT_FILE)

// 定義 
#define	C62EMU_LOGGER				c62emu::Logger::getInstance()
#define	C62EMU_LOG_TRACE(cate, fmt, ...)	\
	C62EMU_LOGGER->print(C62EMU_LOG_LEVEL_TRACE, cate, fmt, ##__VA_ARGS__) 
#define	C62EMU_LOG_DEBUG(cate, fmt, ...)	\
	C62EMU_LOGGER->print(C62EMU_LOG_LEVEL_DEBUG, cate, fmt, ##__VA_ARGS__) 
#define	C62EMU_LOG_INFO(cate, fmt, ...)		\
	C62EMU_LOGGER->print(C62EMU_LOG_LEVEL_INFO, cate, fmt, ##__VA_ARGS__) 
#define	C62EMU_LOG_WARN(cate, fmt, ...)		\
	C62EMU_LOGGER->print(C62EMU_LOG_LEVEL_WARN, cate, fmt, ##__VA_ARGS__) 
#define	C62EMU_LOG_ERROR(cate, fmt, ...)	\
	C62EMU_LOGGER->print(C62EMU_LOG_LEVEL_ERROR, cate, fmt, ##__VA_ARGS__) 


namespace c62emu {

class Logger {
public:
	static c62emu::Logger *getInstance();

	Logger();
	virtual ~Logger();

	s32 init(s32 lv, s32 output, const char *filePath);
	void print(s32 lv, const char *category, const char *fmt, ...);

	inline void setLevel(s32 lv) {
		mLevel = lv;
	}
	inline void setOutput(s32 output) {
		mOutput = output;
	}

private:
	void CloseFile();
	void VPrint(s32 lv, const char *category, const char *fmt, va_list args);
	const char *LevelStr(s32 lv);

	s32		mLevel;
	s32		mOutput;
	FILE	*mFile;
};

}	// c62emu

#endif	// __C62EMU_LOGGER_H__
