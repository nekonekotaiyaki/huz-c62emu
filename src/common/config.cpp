//--------------------------------------------------------------------------------------------------
// File		: config.cpp
// Desc		: コンフィグユーティリティ 
//--------------------------------------------------------------------------------------------------
#include "config.h"
#include "logger.h"
#include <fstream>
#include <sstream>

#define	DEFAULT_CONFIG_PATH	"c62emu.cfg"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// getInstance
// Desc		: シングルトン 
// Return	: なし 
// Return	: インスタンス 
//--------------------------------------------------------------------------------------------------
Config *Config::getInstance()
{
	static Config inst;
	return (&inst);
}

//--------------------------------------------------------------------------------------------------
// Config
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Config::Config()
{
}
//--------------------------------------------------------------------------------------------------
// ~Config
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Config::~Config()
{
}
//--------------------------------------------------------------------------------------------------
// load
// Desc		: コンフィグファイルのロードを行う 
// Param	: コンフィグファイルのパス。nullptr なら、今のフォルダーの c62emu.cfg 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Config::load(const char *filePath)
{
	std::string cfg = std::string(DEFAULT_CONFIG_PATH);

	// nullならデフォルト 
	if (filePath) {
		cfg = std::string(filePath);
	}

	// 開く 
	std::ifstream file(cfg);
	if (!file.is_open()) {
		C62EMU_LOG_ERROR("config", "failed to open config file.: %s", cfg.c_str());
		return (-1);
	}

	// メモリに読み込み 
	std::stringstream buffer;
	buffer << file.rdbuf();
	
	// パース 
	try {
		mData = nlohmann::json::parse(
			buffer.str(),
			/*callback=*/nullptr,
			/*allow_exceptions=*/true,
			/*ignore_comment=*/true);
	}
	catch (const nlohmann::json::parse_error &e) {
		C62EMU_LOG_ERROR("config", "failed to parse config file.: %s\n", e.what());
		return (-1);
	}

	C62EMU_LOG_INFO("config", "loaded config.: %s", cfg.c_str());
	return (0);
}
//--------------------------------------------------------------------------------------------------
// getInt
// Desc		: Intを返す 
// Param	: セクション名 
//			: キー 
//			: デフォルト値 
// Return	: 値  
//--------------------------------------------------------------------------------------------------
s32 Config::getInt(const char *section, const char *key, s32 defValue)
{
	if (!mData.contains(section) || !mData[section].contains(key)) {
		return (defValue);
	}
	return (mData[section][key].get<s32>());
}
//--------------------------------------------------------------------------------------------------
// getBool
// Desc		: Boolを返す 
// Param	: セクション名 
//			: キー 
//			: デフォルト値 
// Return	: 値  
//--------------------------------------------------------------------------------------------------
bool Config::getBool(const char *section, const char *key, bool defValue)
{
	if (!mData.contains(section) || !mData[section].contains(key)) {
		return (defValue);
	}
	return (mData[section][key].get<bool>());
}
//--------------------------------------------------------------------------------------------------
// getString
// Desc		: 文字列を返す 
// Param	: セクション名 
//			: キー 
//			: デフォルト値 
// Return	: 文字列   
//--------------------------------------------------------------------------------------------------
std::string Config::getString(const char *section, const char *key, const char *defValue)
{
	if (!mData.contains(section) || !mData[section].contains(key)) {
		return (std::string(defValue));
	}
	return (mData[section][key].get<std::string>());
}

}	// c62emu

