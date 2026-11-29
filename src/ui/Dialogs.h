#pragma once

#include <Messenger.h>
#include <Window.h>

#include "../core/Model.h"

class BTextControl;
class BCheckBox;

class NameDialog : public BWindow {
public:
	static void Ask(BMessenger target, const char* title,
		const char* initial, uint32 messageWhat);

	virtual void MessageReceived(BMessage* message);

private:
	NameDialog(BMessenger target, const char* title, const char* initial,
		uint32 messageWhat);

	BMessenger fTarget;
	BTextControl* fName = nullptr;
	uint32 fWhat;
};

class SettingsWindow : public BWindow {
public:
	SettingsWindow(blanket::Settings& settings, BMessenger target);

	virtual void MessageReceived(BMessage* message);

private:
	blanket::Settings& fSettings;
	BMessenger fTarget;
	BCheckBox* fBackground = nullptr;
	BCheckBox* fStartPaused = nullptr;
	BCheckBox* fInhibit = nullptr;
	BCheckBox* fDark = nullptr;
};
