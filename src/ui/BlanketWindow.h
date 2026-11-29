#pragma once

#include <vector>

#include <Window.h>

#include "../core/Model.h"

class BButton;
class BFilePanel;
class BMenu;
class BMenuBar;
class BMenuItem;
class BScrollView;
class BSlider;
class SoundTile;

namespace blanket {
class AudioEngine;
}

class BlanketWindow : public BWindow {
public:
	BlanketWindow(BRect frame, blanket::Settings& settings,
		blanket::AudioEngine& audio);
	virtual ~BlanketWindow();

	virtual void MessageReceived(BMessage* message);
	virtual bool QuitRequested();

private:
	void BuildMenu();
	void RefreshPresetMenu();
	void BuildTiles();
	void RefreshTiles();
	void ApplyPreset();
	void UpdatePlayButton();
	void SetSoundEnabled(size_t index, bool enabled);
	void SetSoundVolume(size_t index, float volume);
	void ResetSound(size_t index);
	void ResetAllVolumes();
	void AddSoundFiles(BMessage* message);
	void RemoveSound(size_t index);
	void RenameSound(size_t index, const char* name);
	void SavePreset(const char* name);
	void SaveSettings();

	blanket::Preset* ActivePreset();
	blanket::SoundSpec* SoundAt(size_t index);

	BMenuBar* fMenuBar = nullptr;
	BMenu* fPresetMenu = nullptr;
	BMenuItem* fHideInactive = nullptr;
	BScrollView* fScroller = nullptr;
	BView* fGridView = nullptr;
	BView* fBottomBar = nullptr;
	BButton* fPlayPause = nullptr;
	BSlider* fMaster = nullptr;
	BFilePanel* fFilePanel = nullptr;

	bool fMaximized = false;
	blanket::Settings& fSettings;
	blanket::AudioEngine& fAudio;
	std::vector<blanket::SoundSpec> fSounds;
	std::vector<SoundTile*> fTiles;
	size_t fRenameIndex = 0;
};
