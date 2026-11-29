// Tiny text settings store. Portable and dependency-free; the Be layer only
// decides which path to pass in (B_USER_SETTINGS_DIRECTORY/Blanket/settings).
#pragma once

#include <string>

#include "Model.h"

namespace blanket {

class SettingsStore {
public:
	static Settings Load(const std::string& path);
	static bool Save(const std::string& path, const Settings& settings);

private:
	static std::string Escape(const std::string& value);
	static std::string Unescape(const std::string& value);
	static std::string EncodeVolumes(
		const std::map<std::string, float>& volumes);
	static std::map<std::string, float> DecodeVolumes(
		const std::string& value);
	static std::string EncodeMuted(
		const std::map<std::string, bool>& muted);
	static std::map<std::string, bool> DecodeMuted(
		const std::string& value);
};

}  // namespace blanket
