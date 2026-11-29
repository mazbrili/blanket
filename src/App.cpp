#include <Application.h>
#include <Catalog.h>
#include <Directory.h>
#include <FindDirectory.h>
#include <Message.h>
#include <Path.h>
#include <Resources.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "core/Model.h"
#include "core/SettingsStore.h"
#include "hokku/AudioEngine.h"
#include "ui/BlanketWindow.h"
#include "ui/Messages.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "BlanketApp"

using namespace blanket;

class BlanketApp : public BApplication {
public:
	BlanketApp();
	virtual ~BlanketApp();

	virtual void ReadyToRun();
	virtual void MessageReceived(BMessage* message);
	virtual bool QuitRequested();

private:
	void Save();
	std::string SettingsPath();

	Settings fSettings;
	AudioEngine fAudio;
	BlanketWindow* fWindow = nullptr;
};

BlanketApp::BlanketApp()
	: BApplication("application/x-vnd.idumych.Blanket")
{
}

BlanketApp::~BlanketApp()
{
	fAudio.Shutdown();
}

std::string
BlanketApp::SettingsPath()
{
	BPath path;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &path) != B_OK)
		return "";
	if (path.Append("Blanket") != B_OK)
		return "";
	create_directory(path.Path(), 0755);
	if (path.Append("settings") != B_OK)
		return "";
	return path.Path();
}

void
BlanketApp::ReadyToRun()
{
	std::string path = SettingsPath();
	if (!path.empty())
		fSettings = SettingsStore::Load(path);
	if (fSettings.presets.empty())
		fSettings = DefaultSettings();
	if (fSettings.startPaused)
		fSettings.playing = false;

	status_t status = fAudio.Init();
	if (status != B_OK)
		std::fprintf(stderr, "Blanket: audio output failed: %s\n",
			strerror(status));

	BResources* resources = AppResources();
	for (const auto& sound : BuiltinSounds()) {
		if (!fAudio.LoadEmbedded(resources, sound.id, sound.resourceId))
			std::fprintf(stderr, "Blanket: cannot load sound %s\n",
				sound.id.c_str());
	}
	for (const auto& sound : BuiltinNoises()) {
		if (!fAudio.LoadEmbedded(resources, sound.id, sound.resourceId))
			fAudio.LoadNoise(sound.id, sound.noise && sound.id == "pink-noise");
	}
	for (const auto& sound : fSettings.customSounds) {
		if (!sound.path.empty() && !fAudio.LoadFile(sound.id, sound.path))
			std::fprintf(stderr, "Blanket: cannot load %s\n",
				sound.path.c_str());
	}

	BRect frame(0, 0, fSettings.window.width > 300
		? fSettings.window.width : 520,
		fSettings.window.height > 240 ? fSettings.window.height : 600);
	fWindow = new BlanketWindow(frame, fSettings, fAudio);
	fWindow->Show();
}

void
BlanketApp::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kSaveSettings:
			Save();
			break;
		default:
			BApplication::MessageReceived(message);
	}
}

bool
BlanketApp::QuitRequested()
{
	Save();
	return BApplication::QuitRequested();
}

void
BlanketApp::Save()
{
	std::string path = SettingsPath();
	if (path.empty())
		return;
	if (!SettingsStore::Save(path, fSettings))
		std::fprintf(stderr, "Blanket: cannot write settings to %s\n",
			path.c_str());
}

int
main()
{
	BlanketApp app;
	app.Run();
	return 0;
}
