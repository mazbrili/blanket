#include "SettingsStore.h"

#include <fstream>
#include <sstream>
#include <vector>

namespace blanket {

std::string
SettingsStore::Escape(const std::string& value)
{
	std::string result;
	for (char c : value) {
		switch (c) {
			case '\\': result += "\\\\"; break;
			case '|': result += "\\|"; break;
			case '=': result += "\\="; break;
			case '\n': result += "\\n"; break;
			default: result += c;
		}
	}
	return result;
}

std::string
SettingsStore::Unescape(const std::string& value)
{
	std::string result;
	for (size_t i = 0; i < value.size(); i++) {
		if (value[i] != '\\' || i + 1 >= value.size()) {
			result += value[i];
			continue;
		}
		char next = value[++i];
		switch (next) {
			case 'n': result += '\n'; break;
			default: result += next;
		}
	}
	return result;
}

static std::vector<std::string>
SplitEscaped(const std::string& value, char delimiter)
{
	std::vector<std::string> parts;
	std::string current;
	bool escaped = false;
	for (char c : value) {
		if (escaped) {
			current += '\\';
			current += c;
			escaped = false;
		} else if (c == '\\') {
			escaped = true;
		} else if (c == delimiter) {
			parts.push_back(current);
			current.clear();
		} else {
			current += c;
		}
	}
	parts.push_back(current);
	return parts;
}

std::string
SettingsStore::EncodeVolumes(const std::map<std::string, float>& volumes)
{
	std::string result;
	for (const auto& item : volumes) {
		if (!result.empty())
			result += ',';
		result += Escape(item.first) + ":" + std::to_string(item.second);
	}
	return result;
}

std::map<std::string, float>
SettingsStore::DecodeVolumes(const std::string& value)
{
	std::map<std::string, float> result;
	for (const auto& part : SplitEscaped(value, ',')) {
		auto fields = SplitEscaped(part, ':');
		if (fields.size() == 2) {
			try {
				result[Unescape(fields[0])] = std::stof(fields[1]);
			} catch (...) {
				// Ignore malformed saved values.
			}
		}
	}
	return result;
}

std::string
SettingsStore::EncodeMuted(const std::map<std::string, bool>& muted)
{
	std::string result;
	for (const auto& item : muted) {
		if (!result.empty())
			result += ',';
		result += Escape(item.first) + ":" + (item.second ? "1" : "0");
	}
	return result;
}

std::map<std::string, bool>
SettingsStore::DecodeMuted(const std::string& value)
{
	std::map<std::string, bool> result;
	for (const auto& part : SplitEscaped(value, ',')) {
		auto fields = SplitEscaped(part, ':');
		if (fields.size() == 2)
			result[Unescape(fields[0])] = fields[1] == "1";
	}
	return result;
}

Settings
SettingsStore::Load(const std::string& path)
{
	Settings settings = DefaultSettings();
	std::ifstream file(path);
	if (!file.good())
		return settings;

	std::string line;
	while (std::getline(file, line)) {
		size_t equal = line.find('=');
		if (equal == std::string::npos)
			continue;
		std::string key = line.substr(0, equal);
		std::string value = line.substr(equal + 1);

		if (key == "master")
			settings.masterVolume = Clamp01(std::stof(value));
		else if (key == "playing")
			settings.playing = value == "1";
		else if (key == "background")
			settings.background = value == "1";
		else if (key == "startpaused")
			settings.startPaused = value == "1";
		else if (key == "inhibit")
			settings.inhibitSuspension = value == "1";
		else if (key == "dark")
			settings.darkMode = value == "1";
		else if (key == "active")
			settings.activePreset = Unescape(value);
		else if (key == "window") {
			std::istringstream stream(value);
			char comma1, comma2, comma3, comma4;
			stream >> settings.window.width >> comma1 >> settings.window.height
				>> comma2 >> settings.window.x >> comma3
				>> settings.window.y >> comma4 >> settings.window.maximized;
		} else if (key == "preset") {
			auto fields = SplitEscaped(value, '|');
			if (fields.size() >= 2) {
				Preset preset;
				preset.id = Unescape(fields[0]);
				preset.name = Unescape(fields[1]);
				preset.hideInactive = fields.size() > 2 && fields[2] == "1";
				if (fields.size() > 3)
					preset.volumes = DecodeVolumes(fields[3]);
				if (fields.size() > 4)
					preset.muted = DecodeMuted(fields[4]);
				bool replaced = false;
				for (auto& existing : settings.presets) {
					if (existing.id == preset.id) {
						existing = preset;
						replaced = true;
						break;
					}
				}
				if (!replaced)
					settings.presets.push_back(preset);
			}
		} else if (key == "custom") {
			auto fields = SplitEscaped(value, '|');
			if (fields.size() >= 3) {
				SoundSpec sound;
				sound.id = Unescape(fields[0]);
				sound.title = Unescape(fields[1]);
				sound.path = Unescape(fields[2]);
				sound.custom = true;
				settings.customSounds.push_back(sound);
			}
		}
	}
	return settings;
}

bool
SettingsStore::Save(const std::string& path, const Settings& settings)
{
	std::ofstream file(path);
	if (!file.good())
		return false;

	file << "master=" << settings.masterVolume << "\n";
	file << "playing=" << (settings.playing ? 1 : 0) << "\n";
	file << "background=" << (settings.background ? 1 : 0) << "\n";
	file << "startpaused=" << (settings.startPaused ? 1 : 0) << "\n";
	file << "inhibit=" << (settings.inhibitSuspension ? 1 : 0) << "\n";
	file << "dark=" << (settings.darkMode ? 1 : 0) << "\n";
	file << "active=" << Escape(settings.activePreset) << "\n";
	file << "window=" << settings.window.width << "," << settings.window.height
		<< "," << settings.window.x << "," << settings.window.y << ","
		<< (settings.window.maximized ? 1 : 0) << "\n";
	for (const auto& preset : settings.presets) {
		file << "preset=" << Escape(preset.id) << "|" << Escape(preset.name)
			<< "|" << (preset.hideInactive ? 1 : 0) << "|"
			<< EncodeVolumes(preset.volumes) << "|"
			<< EncodeMuted(preset.muted) << "\n";
	}
	for (const auto& sound : settings.customSounds) {
		file << "custom=" << Escape(sound.id) << "|" << Escape(sound.title)
			<< "|" << Escape(sound.path) << "\n";
	}
	return file.good();
}

}  // namespace blanket
