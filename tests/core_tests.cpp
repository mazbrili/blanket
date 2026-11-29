#include <cassert>
#include <cmath>
#include <iostream>
#include <string>

#include "Model.h"
#include "Mixer.h"
#include "SettingsStore.h"

using namespace blanket;

static void TestModel() {
	assert(BuiltinSounds().size() == 12);
	assert(BuiltinNoises().size() == 2);
	assert(DefaultSettings().presets.size() == 1);
	assert(Clamp01(-1) == 0);
	assert(Clamp01(2) == 1);
}

static void TestMixer() {
	Mixer mixer;
	mixer.SetMaster(0.5f);
	std::vector<float> samples = {1, 1, 1, 1};
	mixer.AddLoop("a", samples, 1.0f, true);
	float out[4] = {9, 9, 9, 9};
	mixer.Mix(out, 2);
	assert(std::fabs(out[0] - 0.5f) < 0.0001f);
	mixer.SetEnabled("a", false);
	mixer.Mix(out, 2);
	assert(out[0] == 0);
	mixer.Remove("a");
	assert(!mixer.Has("a"));

	auto white = MakeWhiteNoise(4, 1);
	auto pink = MakePinkNoise(4, 1);
	assert(white.size() == 8 && pink.size() == 8);
	assert(std::fabs(white[0]) <= 1.0f);
}

static void TestSettings() {
	Settings settings = DefaultSettings();
	settings.masterVolume = 0.42f;
	settings.playing = true;
	settings.window.width = 640;
	settings.window.x = 10;
	settings.presets[0].volumes["rain"] = 0.25f;
	settings.presets[0].muted["rain"] = true;
	settings.customSounds.push_back(
		{"custom-1", "My rain|sample", false, true, "/tmp/a=b.ogg"});
	assert(SettingsStore::Save("/tmp/opencode-blanket-settings.txt", settings));
	Settings loaded = SettingsStore::Load("/tmp/opencode-blanket-settings.txt");
	assert(std::fabs(loaded.masterVolume - 0.42f) < 0.0001f);
	assert(loaded.playing);
	assert(loaded.window.width == 640 && loaded.window.x == 10);
	assert(std::fabs(loaded.presets[0].volumes["rain"] - 0.25f) < 0.0001f);
	assert(loaded.presets[0].muted["rain"]);
	assert(loaded.customSounds.size() == 1);
	assert(loaded.customSounds[0].title == "My rain|sample");
	assert(loaded.customSounds[0].path == "/tmp/a=b.ogg");
}

int main() {
	TestModel();
	TestMixer();
	TestSettings();
	std::cout << "core tests passed\n";
	return 0;
}
