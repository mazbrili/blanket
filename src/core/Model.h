// Portable model for Blanket. No Haiku headers here.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace blanket {

// The .rdef imports the fourteen Ogg files with these consecutive ids.
constexpr int32_t kFirstSoundResource = 100;

struct SoundSpec {
	std::string id;
	std::string title;
	bool noise = false;
	bool custom = false;
	std::string path;
	int32_t resourceId = 0;
};

struct Preset {
	std::string id;
	std::string name;
	std::map<std::string, float> volumes;
	std::map<std::string, bool> muted;
	bool hideInactive = false;
};

struct WindowState {
	int width = 520;
	int height = 600;
	int x = -1;
	int y = -1;
	bool maximized = false;
};

struct Settings {
	float masterVolume = 1.0f;
	bool playing = true;
	bool background = false;
	bool startPaused = false;
	bool inhibitSuspension = true;
	bool darkMode = false;
	std::string activePreset = "default";
	std::vector<Preset> presets;
	std::vector<SoundSpec> customSounds;
	WindowState window;
};

std::vector<SoundSpec> BuiltinSounds();
std::vector<SoundSpec> BuiltinNoises();
Preset DefaultPreset();
Settings DefaultSettings();
std::string NewPresetId(const std::vector<Preset>& presets);
float Clamp01(float value);

}  // namespace blanket
