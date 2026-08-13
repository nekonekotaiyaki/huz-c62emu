//--------------------------------------------------------------------------------------------------
// File		: config.h
// Desc		: コンフィグ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_CONFIG_H__
#define	__C62EMU_CONFIG_H__

#include "types.h"
#include <nlohmann/json.hpp>
#include <string>

// 定義 
#define	C62EMU_CONFIG	c62emu::Config::getInstance()


namespace c62emu {

class Config {
public:
	static c62emu::Config *getInstance();

	Config();
	virtual ~Config();

	s32 load(const char *filePath=nullptr);
	s32 getInt(const char *section, const char *key, s32 defValue=0);
	bool getBool(const char *section, const char *key, bool defValue=false);
	std::string getString(const char *section, const char *key, const char *devValue="");

private:
	nlohmann::json	mData;
};

}	// c62emu

#endif	// __C62EMU_CONFIG_H__

