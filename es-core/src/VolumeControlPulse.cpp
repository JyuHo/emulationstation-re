#include "VolumeControlPulse.h"

#ifdef _ENABLE_PULSE_

#include "Log.h"
#include "utils/StringUtil.h"

#include <condition_variable>
#include <mutex>
#include <thread>

#include <pulse/pulseaudio.h>

class PulseAudioControl
{
#define DEFAULT_SINK_NAME "@DEFAULT_SINK@"

  public:
	PulseAudioControl()
	{
		mContext = nullptr;
		mMainLoop = nullptr;

		mReady = 0;
		mMute = 0;
		mVolume = 100;

		mThread = new std::thread(&PulseAudioControl::run, this);
		WaitEvent();

		LOG(LogDebug) << "PulseAudioControl. Ready = " << mReady;
	}

	~PulseAudioControl()
	{
		exit();
	}

	bool isReady()
	{
		return mContext != nullptr && mReady;
	}

	int getVolume()
	{
		return mVolume;
	}

	void setVolume(int value, bool setSinkVolume = true)
	{
		mVolume = value;

		if (mContext == nullptr || !setSinkVolume)
			return;

		pa_operation* o = pa_context_get_sink_info_by_name(mContext, DEFAULT_SINK_NAME, set_sink_volume_callback, this);
		if (o != NULL)
			pa_operation_unref(o);
	}

	void exit()
	{
		LOG(LogDebug) << "PulseAudioControl.exit";

		mReady = false;

		if (mThread != nullptr)
		{
			if (mMainLoop != nullptr)
			{
				pa_mainloop_quit(mMainLoop, 0);
			}
			mThread->join();
			mThread = nullptr;
		}
	}

	void run()
	{
		mMainLoop = pa_mainloop_new();
		pa_mainloop_api* pa_mlapi = pa_mainloop_get_api(mMainLoop);

		pa_signal_init(pa_mlapi);

		mContext = pa_context_new(pa_mlapi, "EmulationStation");

		pa_context_set_state_callback(mContext, context_state_callback, this);
		pa_context_connect(mContext, nullptr, pa_context_flags::PA_CONTEXT_NOFLAGS, nullptr);

		int result = 0;
		pa_mainloop_run(mMainLoop, &result);

		pa_context_unref(mContext);
		pa_mainloop_free(mMainLoop);
		mMainLoop = nullptr;

		LOG(LogDebug) << "PulseAudioControl End Mainloop";
	}

  private:
	static void quit(void* /*userdata*/, int /*code*/)
	{
	}

	static void simple_callback(pa_context* c, int success, void* userdata)
	{
		if (!success)
		{
			LOG(LogError) << "PulseAudioControl Failure : " << pa_strerror(pa_context_errno(c));
			quit(userdata, 1);
		}
	}

	static void get_sink_volume_callback(pa_context* c, const pa_sink_info* i, int is_last, void* userdata)
	{
		PulseAudioControl* pThis = (PulseAudioControl*)userdata;

		int channel = 0;

		if (is_last == 0)
		{
			pThis->mMute = i->mute;
			pThis->mVolume = (unsigned)(((uint64_t)i->volume.values[channel] * 100 + (uint64_t)PA_VOLUME_NORM / 2) / (uint64_t)PA_VOLUME_NORM);
		}
	}

	static void set_sink_volume_callback(pa_context* c, const pa_sink_info* i, int is_last, void* userdata)
	{
		PulseAudioControl* pThis = (PulseAudioControl*)userdata;

		pa_cvolume cv;

		if (is_last == 0)
		{
			pa_cvolume_set(&cv, i->channel_map.channels, (pa_volume_t)(pThis->mVolume * (double)PA_VOLUME_NORM / 100));
			pa_operation_unref(pa_context_set_sink_volume_by_name(c, DEFAULT_SINK_NAME, &cv, simple_callback, NULL));
		}
	}

	static void subscribe_callback(pa_context* c, pa_subscription_event_type_t type, uint32_t idx, void* userdata)
	{
		unsigned facility = type & PA_SUBSCRIPTION_EVENT_FACILITY_MASK;
		pa_operation* o = NULL;

		switch (facility)
		{
		case PA_SUBSCRIPTION_EVENT_SINK:
			if ((o = pa_context_get_sink_info_by_name(c, DEFAULT_SINK_NAME, get_sink_volume_callback, userdata)) != NULL)
				pa_operation_unref(o);
			break;
		}
	}

	static void context_state_callback(pa_context* c, void* userdata)
	{
		PulseAudioControl* pThis = (PulseAudioControl*)userdata;

		switch (pa_context_get_state(c))
		{
		case PA_CONTEXT_CONNECTING:
		case PA_CONTEXT_AUTHORIZING:
		case PA_CONTEXT_SETTING_NAME:
			break;

		case PA_CONTEXT_READY:
			LOG(LogDebug) << "PulseAudioControl Ready";

			pa_context_set_subscribe_callback(c, subscribe_callback, userdata);
			pa_context_subscribe(c, PA_SUBSCRIPTION_MASK_SINK, NULL, NULL);

			pThis->mReady = 1;
			pThis->FireEvent();
			break;

		case PA_CONTEXT_TERMINATED:
			LOG(LogDebug) << "PulseAudioControl Context terminated";
			pThis->mReady = 0;
			break;

		case PA_CONTEXT_FAILED:
		default:
			LOG(LogError) << "PulseAudioControl Connection failure : " << pa_strerror(pa_context_errno(c));
			pThis->mReady = 0;
			pThis->FireEvent();

			quit(userdata, 1);
		}
	}

  private:
	int mReady;
	int mMute;
	int mVolume;

	void FireEvent()
	{
		mEvent.notify_one();
	}

	void WaitEvent()
	{
		std::unique_lock<std::mutex> lock(mLock);
		mEvent.wait(lock);
	}

	std::thread* mThread;

	std::mutex mLock;
	std::condition_variable mEvent;

	pa_context* mContext;
	pa_mainloop* mMainLoop;
};

static PulseAudioControl PulseAudio;

bool isPulseAudioReady()
{
	return PulseAudio.isReady();
}

int getPulseAudioVolume()
{
	return PulseAudio.getVolume();
}

void setPulseAudioVolume(int value, bool setSinkVolume)
{
	PulseAudio.setVolume(value, setSinkVolume);
}

void exitPulseAudio()
{
	PulseAudio.exit();
}

#endif   // _ENABLE_PULSE_
