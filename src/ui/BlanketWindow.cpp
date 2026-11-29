#include "BlanketWindow.h"

#ifdef APP_COSMOE
#include <AboutWindow.h>
#else
#include <private/interface/AboutWindow.h>
#endif
#include <Application.h>
#include <Button.h>
#include <Catalog.h>
#include <Entry.h>
#include <FilePanel.h>
#include <Menu.h>
#include <MenuBar.h>
#include <MenuItem.h>
#include <Message.h>
#include <Path.h>
#include <ScrollView.h>
#include <Slider.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "Dialogs.h"
#include "Messages.h"
#include "SoundTile.h"
#include "../hokku/AudioEngine.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "BlanketWindow"

using namespace blanket;

namespace {

const float kTileSize = 100.0f;
const float kTileGap = 8.0f;
const int32 kMinColumns = 2;

}  // namespace

BlanketWindow::BlanketWindow(BRect frame, Settings& settings,
	AudioEngine& audio)
	: BWindow(frame, "Blanket", B_TITLED_WINDOW, 0),
	  fMaximized(settings.window.maximized),
	  fSettings(settings),
	  fAudio(audio)
{
	float width = settings.window.width > 300 ? settings.window.width
		: frame.Width();
	float height = settings.window.height > 240 ? settings.window.height
		: frame.Height();
	if (settings.window.x >= 0 && settings.window.y >= 0)
		MoveTo(settings.window.x, settings.window.y);
	ResizeTo(width, height);
	if (fMaximized)
		Zoom();

	BView* content = new BView(Bounds(), "content", B_FOLLOW_ALL, B_WILL_DRAW);
	content->SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	AddChild(content);

	BuildMenu();
	fMenuBar->SetResizingMode(B_FOLLOW_LEFT_RIGHT | B_FOLLOW_TOP);
	content->AddChild(fMenuBar);

	BRect scrollFrame(Bounds());
	scrollFrame.top = fMenuBar->Bounds().Height() + 1;
	scrollFrame.bottom -= 54;
	scrollFrame.left += 4;
	scrollFrame.right -= 4;
	fGridView = new BView(BRect(0, 0, scrollFrame.Width(), 900), "sounds",
		B_FOLLOW_LEFT | B_FOLLOW_TOP, B_WILL_DRAW);
	fGridView->SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	fScroller = new BScrollView("sounds-scroller", fGridView,
		B_FOLLOW_LEFT_RIGHT | B_FOLLOW_TOP_BOTTOM, 0, false, true,
		B_NO_BORDER);
	fScroller->MoveTo(scrollFrame.LeftTop());
	fScroller->ResizeTo(scrollFrame.Width(), scrollFrame.Height());
	content->AddChild(fScroller);

	BRect bottom(Bounds());
	bottom.top = bottom.bottom - 52;
	bottom.left += 8;
	bottom.right -= 8;
	fBottomBar = new BView(bottom, "bottom-bar",
		B_FOLLOW_LEFT_RIGHT | B_FOLLOW_BOTTOM, B_WILL_DRAW);
	fBottomBar->SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	content->AddChild(fBottomBar);

	BRect sliderFrame(12, 8, bottom.Width() - 108, 34);
	fMaster = new BSlider(sliderFrame, "master-volume",
		B_TRANSLATE("Volume"), new BMessage(kMasterVolume), 0, 100,
		B_HORIZONTAL);
	fMaster->SetLimitLabels("0", "100");
	fMaster->SetValue(static_cast<int32>(settings.masterVolume * 100.0f));
	fBottomBar->AddChild(fMaster);

	fPlayPause = new BButton(BRect(bottom.Width() - 100, 6,
		bottom.Width() - 12, 38), "play-pause", "Play",
		new BMessage(kPlayPause));
	fBottomBar->AddChild(fPlayPause);

	fFilePanel = new BFilePanel(B_OPEN_PANEL, new BMessenger(this), nullptr,
		0, true, new BMessage(kAddSoundFiles));

	BuildTiles();
	ApplyPreset();
	UpdatePlayButton();
}

BlanketWindow::~BlanketWindow()
{
	delete fFilePanel;
}

void
BlanketWindow::BuildMenu()
{
	fMenuBar = new BMenuBar(BRect(0, 0, 10000, 20), "menubar");

	BMenu* app = new BMenu("Blanket");
	app->AddItem(new BMenuItem(B_TRANSLATE("About Blanket…"),
		new BMessage(B_ABOUT_REQUESTED)));
	BMenuItem* prefs = new BMenuItem(B_TRANSLATE("Settings…"),
		new BMessage(kOpenSettings));
	prefs->SetShortcut(',', B_COMMAND_KEY);
	app->AddItem(prefs);
	app->AddSeparatorItem();
	BMenuItem* quit = new BMenuItem(B_TRANSLATE("Quit"),
		new BMessage(B_QUIT_REQUESTED));
	quit->SetShortcut('Q', B_COMMAND_KEY);
	app->AddItem(quit);
	fMenuBar->AddItem(app);

	BMenu* sounds = new BMenu(B_TRANSLATE("Sounds"));
	BMenuItem* add = new BMenuItem(B_TRANSLATE("Add sound…"),
		new BMessage(kAddSoundFiles));
	add->SetShortcut('O', B_COMMAND_KEY);
	sounds->AddItem(add);
	sounds->AddItem(new BMenuItem(B_TRANSLATE("Reset volumes"),
		new BMessage(kResetVolumes)));
	fHideInactive = new BMenuItem(B_TRANSLATE("Hide inactive sounds"),
		new BMessage(kHideInactive));
	sounds->AddItem(fHideInactive);
	fMenuBar->AddItem(sounds);

	fPresetMenu = new BMenu(B_TRANSLATE("Presets"));
	fMenuBar->AddItem(fPresetMenu);
	RefreshPresetMenu();
}

void
BlanketWindow::RefreshPresetMenu()
{
	if (fPresetMenu == nullptr)
		return;
	fPresetMenu->RemoveItems(0, fPresetMenu->CountItems(), true);
	for (const auto& preset : fSettings.presets) {
		BMessage* message = new BMessage(kSelectPreset);
		message->AddString("id", preset.id.c_str());
		BMenuItem* item = new BMenuItem(preset.name.c_str(), message);
		item->SetMarked(preset.id == fSettings.activePreset);
		fPresetMenu->AddItem(item);
	}
	fPresetMenu->AddSeparatorItem();
	fPresetMenu->AddItem(new BMenuItem(B_TRANSLATE("Save as new preset…"),
		new BMessage(kNewPreset)));
}

void
BlanketWindow::BuildTiles()
{
	for (auto* tile : fTiles)
		delete tile;
	fTiles.clear();
	fSounds.clear();

	for (const auto& sound : BuiltinSounds())
		fSounds.push_back(sound);
	for (const auto& sound : BuiltinNoises())
		fSounds.push_back(sound);
	for (const auto& sound : fSettings.customSounds)
		fSounds.push_back(sound);

	float available = fGridView->Bounds().Width();
	if (available < kTileSize + kTileGap)
		available = kTileSize + kTileGap;
	int32 columns = static_cast<int32>(available / (kTileSize + kTileGap));
	if (columns < kMinColumns)
		columns = kMinColumns;

	for (size_t i = 0; i <= fSounds.size(); i++) {
		const bool addTile = i == fSounds.size();
		BMessage* volume = new BMessage(kSoundVolume);
		volume->AddInt32("index", static_cast<int32>(i));
		BRect frame(kTileGap + (i % columns) * (kTileSize + kTileGap),
			kTileGap + (i / columns) * (kTileSize + kTileGap),
			kTileGap + (i % columns) * (kTileSize + kTileGap) + kTileSize,
			kTileGap + (i / columns) * (kTileSize + kTileGap) + kTileSize);
		const char* soundId = addTile ? "add" : fSounds[i].id.c_str();
		SoundTile* tile = new SoundTile(frame, "sound",
			static_cast<int32>(i),
			addTile ? B_TRANSLATE("Add…") : fSounds[i].title.c_str(),
			soundId, volume, !addTile && fSounds[i].custom);
		fGridView->AddChild(tile);
		fTiles.push_back(tile);
	}

	float rows = static_cast<float>((fSounds.size() + 1 + columns - 1)
		/ columns);
	fGridView->ResizeTo(fGridView->Bounds().Width(),
		rows * (kTileSize + kTileGap) + kTileGap);
}

void
BlanketWindow::RefreshTiles()
{
	Preset* preset = ActivePreset();
	for (size_t i = 0; i < fTiles.size(); i++) {
		if (i >= fSounds.size()) {
			fTiles[i]->Show();
			continue;
		}

		const std::string& id = fSounds[i].id;
		auto volume = preset->volumes.find(id);
		float value = volume != preset->volumes.end() ? volume->second : 0.5f;
		auto muted = preset->muted.find(id);
		bool active = value > 0.0f
			&& (muted == preset->muted.end() || !muted->second);

		fTiles[i]->SetPlaying(active);
		fTiles[i]->SetVolume(value);
		if (!preset->hideInactive || active)
			fTiles[i]->Show();
		else
			fTiles[i]->Hide();
	}
}

Preset*
BlanketWindow::ActivePreset()
{
	for (auto& preset : fSettings.presets) {
		if (preset.id == fSettings.activePreset)
			return &preset;
	}
	return fSettings.presets.empty() ? nullptr : &fSettings.presets[0];
}

SoundSpec*
BlanketWindow::SoundAt(size_t index)
{
	return index < fSounds.size() ? &fSounds[index] : nullptr;
}

void
BlanketWindow::ApplyPreset()
{
	Preset* preset = ActivePreset();
	if (preset == nullptr)
		return;

	for (const auto& sound : fSounds) {
		auto volume = preset->volumes.find(sound.id);
		float value = volume != preset->volumes.end() ? volume->second : 0.5f;
		auto muted = preset->muted.find(sound.id);
		bool enabled = value > 0.0f
			&& (muted == preset->muted.end() || !muted->second);
		fAudio.SetTrack(sound.id, value, enabled);
	}
	fAudio.SetMaster(fSettings.playing ? fSettings.masterVolume : 0.0f);
	if (fHideInactive != nullptr)
		fHideInactive->SetMarked(preset->hideInactive);
	RefreshTiles();
}

void
BlanketWindow::UpdatePlayButton()
{
	if (fPlayPause != nullptr)
		fPlayPause->SetLabel(fSettings.playing ? B_TRANSLATE("Pause")
			: B_TRANSLATE("Play"));
	fAudio.SetMaster(fSettings.playing ? fSettings.masterVolume : 0.0f);
	RefreshTiles();
}

void
BlanketWindow::SetSoundEnabled(size_t index, bool enabled)
{
	SoundSpec* sound = SoundAt(index);
	Preset* preset = ActivePreset();
	if (sound == nullptr || preset == nullptr)
		return;
	if (enabled && preset->volumes[sound->id] <= 0.0f)
		preset->volumes[sound->id] = 0.5f;
	preset->muted[sound->id] = !enabled;
	fAudio.SetTrack(sound->id, preset->volumes[sound->id], enabled);
	RefreshTiles();
}

void
BlanketWindow::SetSoundVolume(size_t index, float volume)
{
	SoundSpec* sound = SoundAt(index);
	Preset* preset = ActivePreset();
	if (sound == nullptr || preset == nullptr)
		return;
	volume = Clamp01(volume);
	preset->volumes[sound->id] = volume;
	preset->muted[sound->id] = volume <= 0.0f;
	fAudio.SetTrack(sound->id, volume, volume > 0.0f);
	RefreshTiles();
}

void
BlanketWindow::ResetSound(size_t index)
{
	SetSoundVolume(index, 0.5f);
}

void
BlanketWindow::ResetAllVolumes()
{
	Preset* preset = ActivePreset();
	if (preset == nullptr)
		return;
	for (const auto& sound : fSounds) {
		preset->volumes[sound.id] = 0.5f;
		preset->muted[sound.id] = false;
		fAudio.SetTrack(sound.id, 0.5f, true);
	}
	RefreshTiles();
}

void
BlanketWindow::AddSoundFiles(BMessage* message)
{
	entry_ref ref;
	for (int32 i = 0; message->FindRef("refs", i, &ref) == B_OK; i++) {
		BEntry entry(&ref);
		BPath path(&entry);
		if (path.InitCheck() != B_OK || path.Path() == nullptr)
			continue;

		std::string name = path.Leaf() != nullptr ? path.Leaf() : "Custom";
		std::string id;
		for (int32 number = 1;; number++) {
			id = "custom-" + std::to_string(number);
			bool used = false;
			for (const auto& sound : fSettings.customSounds)
				used = used || sound.id == id;
			if (!used)
				break;
		}

		SoundSpec sound{id, name, false, true, path.Path(), 0};
		if (!fAudio.LoadFile(id, path.Path())) {
			std::fprintf(stderr, "Blanket: cannot decode %s\n", path.Path());
			continue;
		}
		fSettings.customSounds.push_back(sound);
	}

	BuildTiles();
	ApplyPreset();
}

void
BlanketWindow::RemoveSound(size_t index)
{
	SoundSpec* sound = SoundAt(index);
	if (sound == nullptr || !sound->custom)
		return;
	std::string id = sound->id;
	fAudio.RemoveTrack(id);
	auto& sounds = fSettings.customSounds;
	sounds.erase(std::remove_if(sounds.begin(), sounds.end(),
		[&](const SoundSpec& item) { return item.id == id; }), sounds.end());
	BuildTiles();
	ApplyPreset();
}

void
BlanketWindow::RenameSound(size_t index, const char* name)
{
	SoundSpec* sound = SoundAt(index);
	if (sound == nullptr || !sound->custom || name == nullptr || *name == '\0')
		return;
	sound->title = name;
	for (auto& item : fSettings.customSounds) {
		if (item.id == sound->id)
			item.title = name;
	}
	if (index < fTiles.size())
		fTiles[index]->SetTitle(name);
}

void
BlanketWindow::SavePreset(const char* name)
{
	if (name == nullptr || *name == '\0')
		return;
	Preset* current = ActivePreset();
	Preset preset;
	preset.id = NewPresetId(fSettings.presets);
	preset.name = name;
	if (current != nullptr) {
		preset.volumes = current->volumes;
		preset.muted = current->muted;
		preset.hideInactive = current->hideInactive;
	}
	fSettings.presets.push_back(preset);
	fSettings.activePreset = preset.id;
	RefreshPresetMenu();
	ApplyPreset();
}

void
BlanketWindow::SaveSettings()
{
	BMessage message(kSaveSettings);
	if (be_app != nullptr)
		be_app->PostMessage(&message);
}

bool
BlanketWindow::QuitRequested()
{
	// The hidden BFilePanel has its own BWindow. Closing it here, before the
	// application tears down the display thread, keeps quit from waiting on
	// that window's looper.
	delete fFilePanel;
	fFilePanel = nullptr;

	BRect frame = Frame();
	fSettings.window.width = static_cast<int>(frame.Width());
	fSettings.window.height = static_cast<int>(frame.Height());
	fSettings.window.x = static_cast<int>(frame.left);
	fSettings.window.y = static_cast<int>(frame.top);
	fSettings.window.maximized = fMaximized;
	SaveSettings();

	// BWindow handles B_QUIT_REQUESTED itself, before MessageReceived(), so
	// closing the window would otherwise leave the application running.
	if (be_app != nullptr)
		be_app->PostMessage(B_QUIT_REQUESTED);
	return true;
}

void
BlanketWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kToggleSound: {
			int32 index;
			if (message->FindInt32("index", &index) != B_OK)
				return;
			if (static_cast<size_t>(index) >= fSounds.size()) {
				fFilePanel->Show();
				return;
			}
			SoundSpec* sound = SoundAt(index);
			Preset* preset = ActivePreset();
			if (sound == nullptr || preset == nullptr)
				return;
			auto muted = preset->muted.find(sound->id);
			bool enabled = muted != preset->muted.end() && muted->second;
			SetSoundEnabled(index, enabled);
			break;
		}
		case kResetSound: {
			int32 index;
			if (message->FindInt32("index", &index) != B_OK)
				return;
			ResetSound(index);
			break;
		}
		case kSoundVolume: {
			int32 index, value;
			if (message->FindInt32("index", &index) != B_OK
				|| message->FindInt32("be:value", &value) != B_OK)
				return;
			SetSoundVolume(index, value / 100.0f);
			break;
		}
		case kMasterVolume: {
			int32 value;
			if (message->FindInt32("be:value", &value) != B_OK)
				return;
			fSettings.masterVolume = Clamp01(value / 100.0f);
			fAudio.SetMaster(fSettings.playing ? fSettings.masterVolume : 0.0f);
			break;
		}
		case kPlayPause:
			fSettings.playing = !fSettings.playing;
			UpdatePlayButton();
			break;
		case kAddSoundFiles:
			AddSoundFiles(message);
			break;
		case kRemoveSound: {
			int32 index;
			if (message->FindInt32("index", &index) != B_OK)
				return;
			RemoveSound(index);
			break;
		}
		case kRenameSound: {
			int32 index;
			if (message->FindInt32("index", &index) != B_OK)
				return;
			SoundSpec* sound = SoundAt(index);
			if (sound == nullptr || !sound->custom)
				return;
			fRenameIndex = index;
			NameDialog::Ask(BMessenger(this), B_TRANSLATE("Rename sound"),
				sound->title.c_str(), kRenameAccepted);
			break;
		}
		case kRenameAccepted: {
			const char* name = nullptr;
			if (message->FindString("name", &name) != B_OK)
				return;
			RenameSound(fRenameIndex, name);
			break;
		}
		case kSelectPreset: {
			const char* id = nullptr;
			if (message->FindString("id", &id) != B_OK)
				return;
			fSettings.activePreset = id;
			RefreshPresetMenu();
			ApplyPreset();
			break;
		}
		case kNewPreset:
			NameDialog::Ask(BMessenger(this), B_TRANSLATE("New preset"), "",
				kSavePreset);
			break;
		case kSavePreset: {
			const char* name = nullptr;
			if (message->FindString("name", &name) != B_OK)
				return;
			SavePreset(name);
			break;
		}
		case kResetVolumes:
			ResetAllVolumes();
			break;
		case kHideInactive: {
			Preset* preset = ActivePreset();
			if (preset != nullptr) {
				preset->hideInactive = !preset->hideInactive;
				if (fHideInactive != nullptr)
					fHideInactive->SetMarked(preset->hideInactive);
				RefreshTiles();
			}
			break;
		}
		case kOpenSettings:
			new SettingsWindow(fSettings, BMessenger(this));
			break;
		case kSettingsSaved:
			if (message->FindBool("background", &fSettings.background) == B_OK
				&& message->FindBool("startpaused", &fSettings.startPaused) == B_OK
				&& message->FindBool("inhibit", &fSettings.inhibitSuspension) == B_OK
				&& message->FindBool("dark", &fSettings.darkMode) == B_OK)
				SaveSettings();
			break;
		case B_ABOUT_REQUESTED: {
			BAboutWindow* about = new BAboutWindow("Blanket",
				"application/x-vnd.idumych.Blanket");
			about->AddDescription(B_TRANSLATE("Listen to ambient sounds."));
			about->AddCopyright(2020, "Rafael Mardojai CM");
			const char* authors[] = {"Rafael Mardojai CM", nullptr};
			about->AddAuthors(authors);
			about->Show();
			break;
		}
		default:
			BWindow::MessageReceived(message);
	}
}
