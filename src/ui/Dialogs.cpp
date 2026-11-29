#include "Dialogs.h"

#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <Control.h>
#include <Message.h>
#include <Messenger.h>
#include <TextControl.h>

#include "Messages.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Dialogs"

NameDialog::NameDialog(BMessenger target, const char* title,
	const char* initial, uint32 messageWhat)
	: BWindow(BRect(0, 0, 340, 120), title, B_MODAL_WINDOW_LOOK,
		B_MODAL_APP_WINDOW_FEEL,
		B_NOT_RESIZABLE | B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS),
	  fTarget(target),
	  fWhat(messageWhat)
{
	BView* view = new BView(Bounds(), "name-view", B_FOLLOW_ALL, B_WILL_DRAW);
	view->SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	AddChild(view);

	fName = new BTextControl(BRect(12, 12, 328, 38), "name",
		B_TRANSLATE("Name:"), initial, new BMessage(kNameAccepted));
	view->AddChild(fName);
	fName->SetAlignment(B_ALIGN_LEFT, B_ALIGN_LEFT);
	fName->TextView()->SelectAll();

	BButton* cancel = new BButton(BRect(228, 52, 328, 78),
		"cancel", B_TRANSLATE("Cancel"), new BMessage(B_QUIT_REQUESTED));
	BButton* ok = new BButton(BRect(112, 52, 216, 78),
		"ok", B_TRANSLATE("OK"), new BMessage(kNameAccepted));
	view->AddChild(cancel);
	view->AddChild(ok);
	ok->MakeDefault(true);

	CenterOnScreen();
}

void
NameDialog::Ask(BMessenger target, const char* title, const char* initial,
	uint32 messageWhat)
{
	new NameDialog(target, title, initial, messageWhat);
}

void
NameDialog::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kNameAccepted: {
			const char* text = fName != nullptr ? fName->Text() : nullptr;
			if (text == nullptr || *text == '\0')
				return;
			BMessage reply(fWhat);
			reply.AddString("name", text);
			fTarget.SendMessage(&reply);
			Quit();
			break;
		}
		case B_QUIT_REQUESTED:
			Quit();
			break;
		default:
			BWindow::MessageReceived(message);
	}
}

SettingsWindow::SettingsWindow(blanket::Settings& settings,
	BMessenger target)
	: BWindow(BRect(0, 0, 360, 220), B_TRANSLATE("Blanket settings"),
		B_TITLED_WINDOW, B_NOT_RESIZABLE | B_NOT_ZOOMABLE),
	  fSettings(settings),
	  fTarget(target)
{
	BView* view = new BView(Bounds(), "settings-view", B_FOLLOW_ALL,
		B_WILL_DRAW);
	view->SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	AddChild(view);

	fBackground = new BCheckBox(BRect(16, 16, 344, 40), "background",
		B_TRANSLATE("Keep playing when closed"),
		new BMessage(kSettingsSaved));
	fBackground->SetValue(settings.background ? B_CONTROL_ON
		: B_CONTROL_OFF);
	view->AddChild(fBackground);

	fStartPaused = new BCheckBox(BRect(16, 50, 344, 74), "startpaused",
		B_TRANSLATE("Start paused"), new BMessage(kSettingsSaved));
	fStartPaused->SetValue(settings.startPaused ? B_CONTROL_ON
		: B_CONTROL_OFF);
	view->AddChild(fStartPaused);

	fInhibit = new BCheckBox(BRect(16, 84, 344, 108), "inhibit",
		B_TRANSLATE("Inhibit suspension while playing"),
		new BMessage(kSettingsSaved));
	fInhibit->SetValue(settings.inhibitSuspension ? B_CONTROL_ON
		: B_CONTROL_OFF);
	view->AddChild(fInhibit);

	fDark = new BCheckBox(BRect(16, 118, 344, 142), "dark",
		B_TRANSLATE("Dark mode"), new BMessage(kSettingsSaved));
	fDark->SetValue(settings.darkMode ? B_CONTROL_ON : B_CONTROL_OFF);
	view->AddChild(fDark);

	BButton* cancel = new BButton(BRect(248, 170, 344, 200),
		"cancel", B_TRANSLATE("Cancel"), new BMessage(B_QUIT_REQUESTED));
	BButton* save = new BButton(BRect(136, 170, 236, 200),
		"save", B_TRANSLATE("Save"), new BMessage(kSettingsSaved));
	view->AddChild(cancel);
	view->AddChild(save);
	save->MakeDefault(true);

	CenterOnScreen();
}

void
SettingsWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kSettingsSaved: {
			BMessage reply(kSettingsSaved);
			reply.AddBool("background", fBackground->Value() == B_CONTROL_ON);
			reply.AddBool("startpaused", fStartPaused->Value() == B_CONTROL_ON);
			reply.AddBool("inhibit", fInhibit->Value() == B_CONTROL_ON);
			reply.AddBool("dark", fDark->Value() == B_CONTROL_ON);
			fTarget.SendMessage(&reply);
			Quit();
			break;
		}
		case B_QUIT_REQUESTED:
			Quit();
			break;
		default:
			BWindow::MessageReceived(message);
	}
}
