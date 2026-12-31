#include "TextToSpeech.h"
#include "Log.h"
#include "LocaleES.h"
#include "es_rust_core_audio.h"
#include "es_rust_text_to_speech.h"
#include "utils/RustText.h"

#if defined(_ENABLE_TTS_)
#include <espeak/speak_lib.h>
#endif

namespace
{
	void applyVoice(const std::string& language, const std::string& voice)
	{
#if defined(_ENABLE_TTS_)
		const std::string languagePart = language.substr(0, 5);
		if (espeak_SetVoiceByName(voice.c_str()) == EE_OK)
			LOG(LogInfo) << "TTS::setLanguage() - set to " << languagePart << " (" << voice << ")";
		else
			LOG(LogError) << "TTS::setLanguage() - Failed with " << languagePart << " (" << voice << ")";
#else
		(void)language;
		(void)voice;
#endif
	}

	struct TtsCallbacks
	{
		EsTtsInitialize initialize = nullptr;
		EsTtsSetVoice setVoice = nullptr;
		EsTtsTerminate terminate = nullptr;
		EsTtsSayMessage sayMessage = nullptr;
		EsTtsIsPlaying isPlaying = nullptr;
		EsTtsCancel cancel = nullptr;
		EsTtsSynth synth = nullptr;
	};

#if defined(_ENABLE_TTS_)
	void synthesize(const std::string& text)
	{
		if (espeak_Synth(text.c_str(), text.size() + 1, 0, POS_CHARACTER, 0, espeakCHARS_UTF8, NULL, NULL) != EE_OK)
			LOG(LogError) << "TTS::say() - Failed";
	}

	bool ttsInitialize(void*)
	{
		return espeak_Initialize(AUDIO_OUTPUT_PLAYBACK, 0, NULL, 0) != EE_INTERNAL_ERROR;
	}

	void ttsSetVoice(void*, EsText language, EsText voice)
	{
		applyVoice(Utils::RustText::text(language), Utils::RustText::text(voice));
	}

	void ttsTerminate(void*)
	{
		if (espeak_Terminate() != EE_OK)
			LOG(LogError) << "TTS::deinit() - Failed to terminate";
	}

	void ttsSayMessage(void*, bool enabled)
	{
		const std::string text = enabled ? _("SCREEN READER ENABLED") : _("SCREEN READER DISABLED");
		if (espeak_IsPlaying() == 1)
			espeak_Cancel();
		synthesize(text);
	}

	bool ttsIsPlaying(void*)
	{
		return espeak_IsPlaying() == 1;
	}

	void ttsCancel(void*)
	{
		espeak_Cancel();
	}

	void ttsSynth(void*, EsText text)
	{
		synthesize(Utils::RustText::text(text));
	}

	const TtsCallbacks TTS_CALLBACKS{
		ttsInitialize, ttsSetVoice, ttsTerminate, ttsSayMessage, ttsIsPlaying, ttsCancel, ttsSynth
	};
#else
	const TtsCallbacks TTS_CALLBACKS;
#endif

}   // namespace

std::weak_ptr<TextToSpeech> TextToSpeech::sInstance;

TextToSpeech::TextToSpeech()
    : mState(es_audio_tts_new())
{
	init();
}

TextToSpeech::~TextToSpeech()
{
	deinit();
	es_audio_tts_free(mState);
}

std::shared_ptr<TextToSpeech>& TextToSpeech::getInstance()
{
	// check if an TextToSpeech instance is already created, if not create one
	static std::shared_ptr<TextToSpeech> sharedInstance = sInstance.lock();
	if (sharedInstance == nullptr)
	{
		sharedInstance.reset(new TextToSpeech);
		sInstance = sharedInstance;
	}
	return sharedInstance;
}

void TextToSpeech::init()
{
	es_audio_tts_init(mState, nullptr, TTS_CALLBACKS.initialize, TTS_CALLBACKS.setVoice);
}

void TextToSpeech::deinit()
{
	es_audio_tts_deinit(mState, nullptr, TTS_CALLBACKS.terminate);
}

bool TextToSpeech::isAvailable()
{
	return es_audio_tts_available(mState);
}

bool TextToSpeech::isEnabled()
{
	return es_audio_tts_enabled(mState);
}

void TextToSpeech::enable(bool v, bool playSay)
{
	es_audio_tts_enable(mState, v, playSay, nullptr,
	    TTS_CALLBACKS.initialize, TTS_CALLBACKS.setVoice, TTS_CALLBACKS.terminate, TTS_CALLBACKS.sayMessage);
}

bool TextToSpeech::toogle()
{
	enable(es_audio_tts_toggle_target(mState));
	return es_audio_tts_enabled(mState);
}

void TextToSpeech::setLanguage(const std::string language)
{
	if (!es_audio_tts_available(mState))
		return;

	const std::string voice = Utils::RustText::text(es_text_to_speech_voice(Utils::RustText::view(language)));
	applyVoice(language, voice);
}

void TextToSpeech::say(const std::string text, bool expand, const std::string lang)
{
	es_audio_tts_say(mState, Utils::RustText::view(text), expand, Utils::RustText::view(lang), nullptr,
	    TTS_CALLBACKS.setVoice, TTS_CALLBACKS.isPlaying, TTS_CALLBACKS.cancel, TTS_CALLBACKS.synth);
}
