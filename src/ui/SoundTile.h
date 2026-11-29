#pragma once

#include <InterfaceDefs.h>
#include <String.h>
#include <View.h>

class BBitmap;
class BMessage;
class BSlider;

class SoundTile : public BView {
public:
	SoundTile(BRect frame, const char* name, int32 index, const char* title,
		const char* soundId, BMessage* volumeMessage, bool custom);
	~SoundTile();

	void SetPlaying(bool playing);
	void SetVolume(float volume);
	void SetTitle(const char* title);
	bool Playing() const { return fPlaying; }
	int32 Index() const { return fIndex; }

protected:
	virtual void Draw(BRect updateRect);
	virtual void MouseDown(BPoint where);

private:
	int32 fIndex;
	BString fTitle;
	int32 fIconResource;
	bool fPlaying = false;
	bool fCustom = false;
	bool fIconLoaded = false;
	BSlider* fVolume = nullptr;
	BBitmap* fIcon = nullptr;
};
