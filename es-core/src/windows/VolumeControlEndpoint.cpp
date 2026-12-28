// The main volume of the default Windows playback device, through IAudioEndpointVolume.
#include "VolumeControl.h"
#include "Log.h"

#include <windows.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>

#include <algorithm>
using Microsoft::WRL::ComPtr;

namespace
{
	ComPtr<IMMDeviceEnumerator> enumerator;
	ComPtr<IAudioEndpointVolume> endpoint;
	DWORD lastCheck = 0;
	int lastVolume = 0;   // for when the output is not there
	bool comReady = false;
	bool comInitialized = false;
	// Reopens the default endpoint so a changed or missing output is followed.
	bool refreshEndpoint(bool force, bool report)
	{
		const DWORD now = GetTickCount();
		if (!force && lastCheck != 0 && now - lastCheck < 500)
			return endpoint.Get() != nullptr;
		lastCheck = now;
		if (enumerator.Get() == nullptr)
			return false;
		ComPtr<IMMDevice> device;
		const HRESULT got = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, device.GetAddressOf());
		if (FAILED(got) || device.Get() == nullptr)
		{
			endpoint.Reset();
			if (report)
				LOG(LogWarning) << "VolumeControl: no default playback device";
			return false;
		}
		ComPtr<IAudioEndpointVolume> opened;
		const HRESULT result = device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr,
		    reinterpret_cast<void**>(opened.GetAddressOf()));
		endpoint = opened;
		if (FAILED(result) || endpoint.Get() == nullptr)
		{
			endpoint.Reset();
			if (report)
				LOG(LogWarning) << "VolumeControl: cannot open the audio endpoint: " << result;
			return false;
		}
		return true;
	}
}   // namespace

void VolumeControl::init()
{
	if (!comReady)
	{
		// as SDL, in the same thread
		const HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
		if (result == S_OK || result == S_FALSE)
		{
			comInitialized = true;
			comReady = true;
		}
		else if (result == RPC_E_CHANGED_MODE)
			comReady = true;   // SDL or another module chose the thread apartment.
		else
		{
			LOG(LogWarning) << "VolumeControl: cannot initialize COM: " << result;
			return;
		}
	}
	if (enumerator.Get() == nullptr)
	{
		const HRESULT result = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
		    __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(enumerator.GetAddressOf()));
		if (FAILED(result) || enumerator.Get() == nullptr)
		{
			enumerator.Reset();
			LOG(LogWarning) << "VolumeControl: cannot open the audio endpoint enumerator: " << result;
			return;
		}
	}
	refreshEndpoint(true, true);
}

void VolumeControl::deinit()
{
	endpoint.Reset();
	enumerator.Reset();
	lastCheck = 0;
	if (comInitialized)
	{
		CoUninitialize();
		comInitialized = false;
	}
	comReady = false;
}

int VolumeControl::getVolume() const
{
	if (!refreshEndpoint(false, false))
		return lastVolume;
	float value = 0.0f;
	const HRESULT result = endpoint->GetMasterVolumeLevelScalar(&value);
	if (FAILED(result))
	{
		LOG(LogWarning) << "VolumeControl: cannot read the master volume: " << result;
		endpoint.Reset();
		lastCheck = 0;
		return lastVolume;
	}
	const int volume = value <= 0.0f ? 0 : value >= 1.0f ? 100
	                                                     : static_cast<int>(value * 100.0f + 0.5f);
	lastVolume = std::clamp(volume, 0, 100);
	return lastVolume;
}

void VolumeControl::setVolume(int volume)
{
	internalVolume = std::clamp(volume, 0, 100);
	lastVolume = internalVolume;
	if (!refreshEndpoint(false, false))
		return;
	const HRESULT result = endpoint->SetMasterVolumeLevelScalar(static_cast<float>(internalVolume) / 100.0f, nullptr);
	if (FAILED(result))
	{
		LOG(LogWarning) << "VolumeControl: cannot set the master volume: " << result;
		endpoint.Reset();
		lastCheck = 0;
	}
}

bool VolumeControl::isAvailable()
{
	getInstance();   // the menus can ask before anything opened it
	return refreshEndpoint(false, false);
}
