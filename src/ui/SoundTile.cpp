#include "SoundTile.h"

#include <Bitmap.h>
#include <Catalog.h>
#include <MenuItem.h>
#include <Message.h>
#include <PopUpMenu.h>
#include <Slider.h>
#include <TranslationUtils.h>
#include <Window.h>

#include <cstring>
#include <string>

#include "Messages.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SoundTile"

namespace {

// PNG resources generated from data/resources/icons/scalable/emblems.
const int32 kSoundWaveIconResource = 214;
const int32 kAddIconResource = 215;

struct SoundIcon {
	const char* id;
	int32 resource;
};

const SoundIcon kSoundIcons[] = {
	{"rain", 200},
	{"storm", 201},
	{"wind", 202},
	{"waves", 203},
	{"stream", 204},
	{"birds", 205},
	{"summer-night", 206},
	{"train", 207},
	{"boat", 208},
	{"city", 209},
	{"coffee-shop", 210},
	{"fireplace", 211},
	{"pink-noise", 212},
	{"white-noise", 213},
	{"sound-wave", kSoundWaveIconResource},
	{"add", kAddIconResource},
};

int32
IconResourceFor(const char* id)
{
	if (id != nullptr) {
		for (const auto& icon : kSoundIcons) {
			if (std::strcmp(id, icon.id) == 0)
				return icon.resource;
		}
	}
	// Custom sounds and anything unknown get the generic wave icon.
	return kSoundWaveIconResource;
}

}  // namespace

SoundTile::SoundTile(BRect frame, const char* name, int32 index,
	const char* title, const char* soundId, BMessage* volumeMessage,
	bool custom)
	: BView(frame, name, B_FOLLOW_NONE, B_WILL_DRAW),
	  fIndex(index),
	  fTitle(title),
	  fIconResource(IconResourceFor(soundId)),
	  fCustom(custom)
{
	SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));

	BRect bounds = Bounds();
	BRect sliderFrame(bounds.left + 8, bounds.bottom - 22,
		bounds.right - 8, bounds.bottom - 8);
	fVolume = new BSlider(sliderFrame, "volume", nullptr, volumeMessage,
		0, 100, B_HORIZONTAL);
	fVolume->SetLimitLabels("0", "100");
	fVolume->SetBarThickness(6);
	fVolume->SetValue(50);
	fVolume->Hide();
	AddChild(fVolume);
}

SoundTile::~SoundTile()
{
	delete fIcon;
}

void
SoundTile::SetPlaying(bool playing)
{
	if (fPlaying == playing)
		return;
	fPlaying = playing;
	if (fVolume != nullptr) {
		if (playing)
			fVolume->Show();
		else
			fVolume->Hide();
	}
	Invalidate();
}

void
SoundTile::SetVolume(float volume)
{
	if (fVolume != nullptr) {
		int32 value = static_cast<int32>(volume * 100.0f + 0.5f);
		if (fVolume->Value() != value)
			fVolume->SetValue(value);
	}
}

void
SoundTile::SetTitle(const char* title)
{
	fTitle = title;
	Invalidate();
}

void
SoundTile::Draw(BRect)
{
	BRect bounds = Bounds();
	rgb_color background = ui_color(B_PANEL_BACKGROUND_COLOR);
	SetHighColor(fPlaying ? tint_color(background, B_DARKEN_2_TINT)
		: background);
	FillRoundRect(bounds, 8, 8);
	SetHighColor(ui_color(B_CONTROL_BORDER_COLOR));
	StrokeRoundRect(bounds, 8, 8);

	font_height fh;
	GetFontHeight(&fh);

	BRect icon(bounds.left + 18, bounds.top + 10,
		bounds.left + 54, bounds.top + 46);
	if (!fIconLoaded) {
		fIconLoaded = true;
		fIcon = BTranslationUtils::GetBitmap('PNG ', fIconResource);
	}
	if (fIcon != nullptr) {
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		DrawBitmap(fIcon, fIcon->Bounds(), icon);
		SetDrawingMode(B_OP_COPY);
		SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
	} else {
		// Keep a readable fallback if the PNG translator or resource is missing.
		SetHighColor(fPlaying ? ui_color(B_NAVIGATION_BASE_COLOR)
			: tint_color(background, B_DARKEN_2_TINT));
		FillRoundRect(icon, 8, 8);

		std::string letter = fTitle.String();
		if (!letter.empty())
			letter = letter.substr(0, 1);
		SetHighColor(ui_color(B_MENU_SELECTED_ITEM_TEXT_COLOR));
		BPoint text(icon.left + (icon.Width() - StringWidth(letter.c_str())) / 2,
			icon.top + (icon.Height() + fh.ascent - fh.descent) / 2);
		DrawString(letter.c_str(), text);
	}

	BString title = fTitle;
	if (title.Length() > 14) {
		title.Truncate(13);
		title += "…";
	}
	SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
	DrawString(title.String(),
		BPoint(bounds.left + 6, icon.bottom + fh.ascent + 10));
}

void
SoundTile::MouseDown(BPoint where)
{
	int32 buttons = 0;
	if (Window() != nullptr && Window()->CurrentMessage() != nullptr)
		Window()->CurrentMessage()->FindInt32("buttons", &buttons);

	if ((buttons & B_SECONDARY_MOUSE_BUTTON) != 0) {
		BPopUpMenu menu(B_TRANSLATE("Sound menu"));
		if (fCustom) {
			BMessage* rename = new BMessage(kRenameSound);
			rename->AddInt32("index", fIndex);
			menu.AddItem(new BMenuItem(B_TRANSLATE("Rename"), rename));
			BMessage* remove = new BMessage(kRemoveSound);
			remove->AddInt32("index", fIndex);
			menu.AddItem(new BMenuItem(B_TRANSLATE("Remove"), remove));
		}
		BMessage* reset = new BMessage(kResetSound);
		reset->AddInt32("index", fIndex);
		menu.AddItem(new BMenuItem(B_TRANSLATE("Reset volume"), reset));
		if (menu.CountItems() > 0)
			menu.AddSeparatorItem();
		BMessage* all = new BMessage(kResetVolumes);
		menu.AddItem(new BMenuItem(B_TRANSLATE("Reset all volumes"), all));
		menu.SetTargetForItems(Window());
		menu.Go(ConvertToScreen(where));
		return;
	}

	BMessage message(kToggleSound);
	message.AddInt32("index", fIndex);
	if (Window() != nullptr)
		Window()->PostMessage(&message);
}
