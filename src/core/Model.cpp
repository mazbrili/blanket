#include "Model.h"

#include <algorithm>
#include <cmath>

namespace blanket {

std::vector<SoundSpec>
BuiltinSounds()
{
	return {
		{"rain",         "Rain",         false, false, "", kFirstSoundResource},
		{"storm",        "Storm",        false, false, "", kFirstSoundResource + 1},
		{"wind",         "Wind",         false, false, "", kFirstSoundResource + 2},
		{"waves",        "Waves",        false, false, "", kFirstSoundResource + 3},
		{"stream",       "Stream",       false, false, "", kFirstSoundResource + 4},
		{"birds",        "Birds",        false, false, "", kFirstSoundResource + 5},
		{"summer-night", "Summer Night", false, false, "", kFirstSoundResource + 6},
		{"train",        "Train",        false, false, "", kFirstSoundResource + 7},
		{"boat",         "Boat",         false, false, "", kFirstSoundResource + 8},
		{"city",         "City",         false, false, "", kFirstSoundResource + 9},
		{"coffee-shop",  "Coffee Shop",  false, false, "", kFirstSoundResource + 10},
		{"fireplace",    "Fireplace",    false, false, "", kFirstSoundResource + 11},
	};
}

std::vector<SoundSpec>
BuiltinNoises()
{
	return {
		{"pink-noise",  "Pink Noise",  true, false, "", kFirstSoundResource + 12},
		{"white-noise", "White Noise", true, false, "", kFirstSoundResource + 13},
	};
}

Preset
DefaultPreset()
{
	Preset preset;
	preset.id = "default";
	preset.name = "Default";
	preset.hideInactive = false;
	for (const auto& sound : BuiltinSounds())
		preset.volumes[sound.id] = 0.5f;
	for (const auto& sound : BuiltinNoises())
		preset.volumes[sound.id] = 0.5f;
	return preset;
}

Settings
DefaultSettings()
{
	Settings settings;
	settings.presets.push_back(DefaultPreset());
	return settings;
}

std::string
NewPresetId(const std::vector<Preset>& presets)
{
	for (int i = 1;; i++) {
		std::string id = "preset-" + std::to_string(i);
		auto found = std::find_if(presets.begin(), presets.end(),
			[&](const Preset& preset) { return preset.id == id; });
		if (found == presets.end())
			return id;
	}
}

float
Clamp01(float value)
{
	if (std::isnan(value))
		return 0.0f;
	return std::max(0.0f, std::min(1.0f, value));
}

}  // namespace blanket
