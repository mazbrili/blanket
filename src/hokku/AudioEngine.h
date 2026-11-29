// Hokku/Cosmoe audio layer: resource decoding, looping and the BSoundPlayer
// callback. The mixer itself lives in src/core and has no Be headers.
#pragma once

#include <SupportDefs.h>

#include <string>

#include "../core/Mixer.h"
#include "../core/Model.h"

class BResources;
class BSoundPlayer;
class BDataIO;
struct media_raw_audio_format;

namespace blanket {

class AudioEngine {
public:
	AudioEngine();
	~AudioEngine();

	status_t Init();
	void Shutdown();

	// Ogg resources are built into the executable as 'OGG ' resources with
	// consecutive ids starting at kFirstSoundResource.
	bool LoadEmbedded(BResources* resources, const std::string& id,
		int32 resourceId);
	bool LoadFile(const std::string& id, const std::string& path);
	void LoadNoise(const std::string& id, bool pink);
	void SetTrack(const std::string& id, float volume, bool enabled);
	void RemoveTrack(const std::string& id);
	void SetMaster(float volume);

	Mixer& Core() { return fMixer; }

private:
	static void PlayerCallback(void* cookie, void* buffer, size_t size,
		const media_raw_audio_format& format);

	static bool Decode(BDataIO* source, std::vector<float>& out);
	static float SampleAt(const unsigned char* data, size_t index,
		uint32 format);

	Mixer fMixer;
	BSoundPlayer* fPlayer = nullptr;
};

}  // namespace blanket
