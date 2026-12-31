#pragma once
#ifndef ES_APP_UINPUT_KEYBOARD_H
#define ES_APP_UINPUT_KEYBOARD_H

// A short-lived uinput keyboard for emulators whose save states can only be
// loaded or saved with keyboard hotkeys (melonDS, Azahar).
class UinputKeyboard
{
  public:
	~UinputKeyboard();

	bool open();

	void press(int code);
	void pressWithShift(int code);
	void pressWithCtrl(int code);

  private:
	void send(int code, int value);
	void sendSteps(int code, int modifier);

	int mFd = -1;
};

#endif
