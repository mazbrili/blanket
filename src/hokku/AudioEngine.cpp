#include "AudioEngine.h"

#include <cstring>
#include <vector>

#include <DataIO.h>
#include <Entry.h>
#include <File.h>
#include <MediaFile.h>
#include <MediaFormats.h>
#include <MediaTrack.h>
#include <Resources.h>
#include <SoundPlayer.h>

#include <cstdio>

namespace blanket {

AudioEngine::AudioEngine() {}

AudioEngine::~AudioEngine()
{
	Shutdown();
}

status_t
AudioEngine::Init()
{
	media_raw_audio_format format;
	format.frame_rate = Mixer::kSampleRate;
	format.channel_count = 2;
	format.format = media_raw_audio_format::B_AUDIO_FLOAT;
	format.byte_order = B_MEDIA_HOST_ENDIAN;
	format.buffer_size = 4096 * 2 * sizeof(float);

	fPlayer = new BSoundPlayer(&format, "Blanket", &AudioEngine::PlayerCallback,
		nullptr, this);
	status_t status = fPlayer->InitCheck();
	if (status == B_OK)
		fPlayer->Start();
	return status;
}

void
AudioEngine::Shutdown()
{
	if (fPlayer != nullptr) {
		fPlayer->Stop();
		delete fPlayer;
		fPlayer = nullptr;
	}
}

void
AudioEngine::PlayerCallback(void* cookie, void* buffer, size_t size,
	const media_raw_audio_format& format)
{
	AudioEngine* engine = static_cast<AudioEngine*>(cookie);
	if (engine == nullptr || format.channel_count != 2
		|| format.format != media_raw_audio_format::B_AUDIO_FLOAT) {
		std::memset(buffer, 0, size);
		return;
	}
	engine->fMixer.Mix(static_cast<float*>(buffer), size / (2 * sizeof(float)));
}

float
AudioEngine::SampleAt(const unsigned char* data, size_t index, uint32 format)
{
	switch (format) {
		case media_raw_audio_format::B_AUDIO_FLOAT: {
			float value;
			std::memcpy(&value, data + index * sizeof(float), sizeof(value));
			return value;
		}
		case media_raw_audio_format::B_AUDIO_SHORT: {
			int16_t value;
			std::memcpy(&value, data + index * sizeof(int16_t), sizeof(value));
			return value / 32768.0f;
		}
		case media_raw_audio_format::B_AUDIO_INT: {
			int32_t value;
			std::memcpy(&value, data + index * sizeof(int32_t), sizeof(value));
			return value / 2147483648.0f;
		}
		case media_raw_audio_format::B_AUDIO_UCHAR: {
			unsigned char value = data[index];
			return (static_cast<float>(value) - 128.0f) / 128.0f;
		}
		case media_raw_audio_format::B_AUDIO_CHAR: {
			signed char value = static_cast<signed char>(data[index]);
			return value / 128.0f;
		}
		default:
			return 0.0f;
	}
}

bool
AudioEngine::Decode(BDataIO* source, std::vector<float>& out)
{
	BMediaFile file(source);
	if (file.InitCheck() != B_OK || file.CountTracks() < 1)
		return false;

	BMediaTrack* track = file.TrackAt(0);
	if (track == nullptr)
		return false;

	media_format format;
	format.type = B_MEDIA_RAW_AUDIO;
	format.u.raw_audio = media_multi_audio_format::wildcard;
	format.u.raw_audio.format = media_raw_audio_format::B_AUDIO_FLOAT;
	format.u.raw_audio.channel_count = 2;
	format.u.raw_audio.frame_rate = Mixer::kSampleRate;
	format.u.raw_audio.byte_order = B_MEDIA_HOST_ENDIAN;

	bool decoded = track->DecodedFormat(&format) == B_OK;
	if (decoded) {
		const uint32 channels = format.u.raw_audio.channel_count;
		const uint32 sampleFormat = format.u.raw_audio.format;
		const int64 total = track->CountFrames();
		std::vector<unsigned char> block(4096 * channels * 4);
		out.clear();
		out.reserve(total > 0 ? total * 2 : 0);

		while (total <= 0 || static_cast<int64>(out.size() / 2) < total) {
			int64 frames = 4096;
			status_t status = track->ReadFrames(block.data(), &frames);
			if (status != B_OK || frames <= 0)
				break;
			for (int64 frame = 0; frame < frames; frame++) {
				float left = SampleAt(block.data(), frame * channels,
					sampleFormat);
				float right = channels > 1
					? SampleAt(block.data(), frame * channels + 1, sampleFormat)
					: left;
				out.push_back(left);
				out.push_back(right);
			}
		}
		decoded = out.size() >= 2;
	}

	file.ReleaseTrack(track);
	return decoded;
}

bool
AudioEngine::LoadEmbedded(BResources* resources, const std::string& id,
	int32 resourceId)
{
	if (resources == nullptr)
		return false;
	size_t size = 0;
	const void* data = resources->LoadResource('OGG ', resourceId, &size);
	if (data == nullptr || size == 0)
		return false;

	BMemoryIO source(data, size);
	std::vector<float> pcm;
	if (!Decode(&source, pcm))
		return false;
	fMixer.AddLoop(id, std::move(pcm), 0.5f, false);
	return true;
}

bool
AudioEngine::LoadFile(const std::string& id, const std::string& path)
{
	BEntry entry(path.c_str());
	entry_ref ref;
	if (entry.GetRef(&ref) != B_OK)
		return false;

	// A BFile is a BDataIO, so one decoder handles resources and disk files.
	BFile* source = new BFile(&ref, B_READ_ONLY);
	if (source->InitCheck() != B_OK) {
		delete source;
		return false;
	}
	std::vector<float> pcm;
	bool decoded = Decode(source, pcm);
	delete source;
	if (!decoded)
		return false;
	fMixer.AddLoop(id, std::move(pcm), 0.5f, false);
	return true;
}

void
AudioEngine::LoadNoise(const std::string& id, bool pink)
{
	auto pcm = pink
		? MakePinkNoise(Mixer::kSampleRate * 5, 7)
		: MakeWhiteNoise(Mixer::kSampleRate * 5, 11);
	fMixer.AddLoop(id, std::move(pcm), 0.35f, false);
}

void
AudioEngine::SetTrack(const std::string& id, float volume, bool enabled)
{
	fMixer.SetVolume(id, volume);
	fMixer.SetEnabled(id, enabled);
}

void
AudioEngine::RemoveTrack(const std::string& id)
{
	fMixer.Remove(id);
}

void
AudioEngine::SetMaster(float volume)
{
	fMixer.SetMaster(volume);
}

}  // namespace blanket
