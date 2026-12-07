#pragma once

// PulseAudio sink control used by VolumeControl when the build enables it.
// The implementation owns the context and main loop and exposes a small
// synchronous API so the caller does not need any PulseAudio headers.
bool isPulseAudioReady();
int getPulseAudioVolume();
void setPulseAudioVolume(int value, bool setSinkVolume = true);
void exitPulseAudio();
