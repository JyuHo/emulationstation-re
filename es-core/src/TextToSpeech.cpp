#include "TextToSpeech.h"
#include "Log.h"
#include "LocaleES.h"
#include "es_rust.h"
#include "utils/RustText.h"

#if defined(_ENABLE_TTS_)
#include <espeak/speak_lib.h>
#endif

std::weak_ptr<TextToSpeech> TextToSpeech::sInstance;

TextToSpeech::TextToSpeech()
{
	m_isAvailable = false;
	m_initialized = false;
	m_enabled = false;

	init();
}

TextToSpeech::~TextToSpeech()
{
	deinit();
}

std::shared_ptr<TextToSpeech> & TextToSpeech::getInstance()
{
	//check if an TextToSpeech instance is already created, if not create one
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
	if (m_initialized)
		return;

#if defined(_ENABLE_TTS_)	
	m_isAvailable = espeak_Initialize(AUDIO_OUTPUT_PLAYBACK, 0, NULL, 0) != EE_INTERNAL_ERROR;
	if (!m_isAvailable)
		return;

	m_initialized = true;

	char* envv = getenv("LANGUAGE");
	if (envv != nullptr && std::string(envv).length() >= 4) 
		setLanguage(envv);
	else
	{
		envv = getenv("LANG");
		if (envv != nullptr && std::string(envv).length() >= 4)					
			setLanguage(envv);					
	}	
#endif
}

void TextToSpeech::deinit()
{
	if (!m_initialized)
		return;

	m_enabled = false;

#if defined(_ENABLE_TTS_)
	if (espeak_Terminate() != EE_OK) {
		LOG(LogError) << "TTS::deinit() - Failed to terminate";
	}
#endif
	m_initialized = false;
}

bool TextToSpeech::isAvailable()
{
	return m_isAvailable;
}

bool TextToSpeech::isEnabled()
{
	return m_enabled;
}

void TextToSpeech::enable(bool v, bool playSay)
{
	if (v == m_enabled)
	{
		if (!v && m_initialized)
			deinit();

		return;
	}

	if (v && !m_initialized)
	{
		init();

		if (!m_initialized)
			return;
	}

	if (m_isAvailable && playSay)
	{
		m_enabled = true; // Force
		say(v ? _("SCREEN READER ENABLED") : _("SCREEN READER DISABLED"));
	}

	m_enabled = v;

	if (!v)
		deinit();
}

bool TextToSpeech::toogle() 
{
	enable(!m_enabled);
	return m_enabled;
}

void TextToSpeech::setLanguage(const std::string language) 
{
	if (m_isAvailable == false)
		return;

#ifdef _ENABLE_TTS_
	std::string language_part1 = language.substr(0, 5);
	const std::string voice = Utils::RustText::text(es_text_to_speech_voice(Utils::RustText::view(language)));
	if (espeak_SetVoiceByName(voice.c_str()) == EE_OK) {
		LOG(LogInfo) << "TTS::setLanguage() - set to " << language_part1 << " (" << voice << ")";
	}
	else {
		LOG(LogError) << "TTS::setLanguage() - Failed with " << language_part1 << " (" << voice << ")";
	}
#endif
}

void TextToSpeech::say(const std::string text, bool expand, const std::string lang)
{
	if (!m_isAvailable || !m_enabled || text.empty())
		return;

#if defined(_ENABLE_TTS_)

	if (!lang.empty())
		setLanguage(lang);

	if (expand == false && espeak_IsPlaying() == 1)
		espeak_Cancel();

	if (espeak_Synth(text.c_str(),
	        text.size() + 1,
	        0,
	        POS_CHARACTER,
	        0,
	        espeakCHARS_UTF8,
	        NULL,
	        NULL) != EE_OK)
	{
		LOG(LogError) << "TTS::say() - Failed";
	}
#endif
}
