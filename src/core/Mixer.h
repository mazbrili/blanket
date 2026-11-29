// Portable looping mixer. The Hokku audio callback feeds Mix() from its own
// thread, so all state is guarded by a mutex.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace blanket {

class Mixer {
public:
	static constexpr uint32_t kSampleRate = 44100;

	void AddLoop(const std::string& id, std::vector<float> stereo,
		float volume, bool enabled);
	void Remove(const std::string& id);
	void SetVolume(const std::string& id, float volume);
	void SetEnabled(const std::string& id, bool enabled);
	void SetMaster(float volume);
	bool Has(const std::string& id) const;
	size_t TrackCount() const;

	// Interleaved stereo float frames, [L, R, L, R, ...].
	void Mix(float* samples, size_t frames);

private:
	struct Track {
		std::vector<float> pcm;
		size_t position = 0;
		float volume = 0.5f;
		bool enabled = false;
	};

	mutable std::mutex fLock;
	std::map<std::string, Track> fTracks;
	float fMaster = 0.75f;
};

// Interleaved stereo test/noise generators, also free of platform headers.
std::vector<float> MakeWhiteNoise(size_t frames, uint32_t seed);
std::vector<float> MakePinkNoise(size_t frames, uint32_t seed);

}  // namespace blanket
