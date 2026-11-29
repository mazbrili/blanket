#include "Mixer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace blanket {

void
Mixer::AddLoop(const std::string& id, std::vector<float> stereo,
	float volume, bool enabled)
{
	if (stereo.size() < 2)
		return;
	if (stereo.size() % 2 != 0)
		stereo.resize(stereo.size() - 1);

	std::lock_guard<std::mutex> guard(fLock);
	Track& track = fTracks[id];
	track.pcm = std::move(stereo);
	track.position = 0;
	track.volume = volume;
	track.enabled = enabled;
}

void
Mixer::Remove(const std::string& id)
{
	std::lock_guard<std::mutex> guard(fLock);
	fTracks.erase(id);
}

void
Mixer::SetVolume(const std::string& id, float volume)
{
	std::lock_guard<std::mutex> guard(fLock);
	auto found = fTracks.find(id);
	if (found != fTracks.end())
		found->second.volume = std::max(0.0f, std::min(1.0f, volume));
}

void
Mixer::SetEnabled(const std::string& id, bool enabled)
{
	std::lock_guard<std::mutex> guard(fLock);
	auto found = fTracks.find(id);
	if (found != fTracks.end())
		found->second.enabled = enabled;
}

void
Mixer::SetMaster(float volume)
{
	std::lock_guard<std::mutex> guard(fLock);
	fMaster = std::max(0.0f, std::min(1.0f, volume));
}

bool
Mixer::Has(const std::string& id) const
{
	std::lock_guard<std::mutex> guard(fLock);
	return fTracks.find(id) != fTracks.end();
}

size_t
Mixer::TrackCount() const
{
	std::lock_guard<std::mutex> guard(fLock);
	return fTracks.size();
}

void
Mixer::Mix(float* samples, size_t frames)
{
	std::lock_guard<std::mutex> guard(fLock);
	for (size_t i = 0; i < frames * 2; i++)
		samples[i] = 0.0f;

	for (auto& entry : fTracks) {
		Track& track = entry.second;
		if (!track.enabled || track.pcm.size() < 2)
			continue;

		const size_t count = track.pcm.size();
		for (size_t frame = 0; frame < frames; frame++) {
			samples[frame * 2] += track.pcm[track.position] * track.volume;
			samples[frame * 2 + 1] += track.pcm[track.position + 1] * track.volume;
			track.position += 2;
			if (track.position >= count)
				track.position = 0;
		}
	}

	for (size_t i = 0; i < frames * 2; i++) {
		float value = samples[i] * fMaster;
		samples[i] = std::max(-1.0f, std::min(1.0f, value));
	}
}

static uint32_t
NextRandom(uint32_t& state)
{
	state = state * 1664525u + 1013904223u;
	return state;
}

std::vector<float>
MakeWhiteNoise(size_t frames, uint32_t seed)
{
	std::vector<float> result(frames * 2);
	uint32_t state = seed;
	for (size_t i = 0; i < frames; i++) {
		float value = (static_cast<float>(NextRandom(state) >> 8) / 8388608.0f)
			- 1.0f;
		result[i * 2] = value * 0.2f;
		result[i * 2 + 1] = value * 0.2f;
	}
	return result;
}

std::vector<float>
MakePinkNoise(size_t frames, uint32_t seed)
{
	// Paul Kellet's economical pink-noise filter, one state per channel.
	std::vector<float> result(frames * 2);
	uint32_t state = seed;
	float b0[2] = {0, 0}, b1[2] = {0, 0}, b2[2] = {0, 0};
	float b3[2] = {0, 0}, b4[2] = {0, 0}, b5[2] = {0, 0}, b6[2] = {0, 0};
	for (size_t frame = 0; frame < frames; frame++) {
		for (int channel = 0; channel < 2; channel++) {
			float white = (static_cast<float>(NextRandom(state) >> 8)
				/ 8388608.0f) - 1.0f;
			b0[channel] = 0.99886f * b0[channel] + white * 0.0555179f;
			b1[channel] = 0.99332f * b1[channel] + white * 0.0750759f;
			b2[channel] = 0.96900f * b2[channel] + white * 0.1538520f;
			b3[channel] = 0.86650f * b3[channel] + white * 0.3104856f;
			b4[channel] = 0.55000f * b4[channel] + white * 0.5329522f;
			b5[channel] = -0.7616f * b5[channel] - white * 0.0168980f;
			float pink = b0[channel] + b1[channel] + b2[channel] + b3[channel]
				+ b4[channel] + b5[channel] + b6[channel] + white * 0.5362f;
			b6[channel] = white * 0.115926f;
			result[frame * 2 + channel] = pink * 0.06f;
		}
	}
	return result;
}

}  // namespace blanket
