#include "Sound.h"

#include "AudioManager.h"
#include "Log.h"
#include "Settings.h"
#include "ThemeData.h"
#include "es_rust_core_audio.h"
#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

std::map<std::string, std::shared_ptr<Sound>> Sound::sMap;

std::shared_ptr<Sound> Sound::get(const std::string& path)
{
	std::string file = ResourceManager::getInstance()->getResourcePath(path);

	auto it = sMap.find(file);
	if (it != sMap.cend())
		return it->second;

	std::shared_ptr<Sound> sound = std::shared_ptr<Sound>(new Sound(file));

	if (AudioManager::isInitialized())
	{
		AudioManager::getInstance()->registerSound(sound);
		sMap[file] = sound;
	}

	return sound;
}

std::shared_ptr<Sound> Sound::getFromTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element)
{
	LOG(LogInfo) << " req sound [" << view << "." << element << "]";

	const ThemeData::ThemeElement* elem = theme->getElement(view, element, "sound");
	if (!elem || !elem->has("path"))
	{
		LOG(LogInfo) << "   (missing)";
		return get("");
	}

	return get(elem->get<std::string>("path"));
}

Sound::Sound(const std::string& path)
    : mState(es_audio_sound_new()), mSampleData(nullptr)
{
	loadFile(path);
}

Sound::~Sound()
{
	deinit();
	es_audio_sound_free(mState);
}

void Sound::loadFile(const std::string& path)
{
	es_audio_sound_set_path(mState, Utils::RustText::view(path));
	init();
}

void Sound::init()
{
	deinit();

	std::string path;
	es_audio_sound_path(mState, &path, Utils::RustText::append);
	const bool enableSounds = Settings::getInstance()->getBool("EnableSounds");
	const bool shouldLoad = es_audio_sound_should_load(mState, AudioManager::isInitialized(), enableSounds, nullptr,
	    [](void*, EsText file)
	    { return Utils::FileSystem::exists(Utils::RustText::text(file)); });
	if (!shouldLoad)
		return;

	// decode the whole file to the mixer format
	mSampleData = Audio::Mixer::loadSample(path);
	if (mSampleData == nullptr)
	{
		LOG(LogError) << "Error loading sound \"" << path << "\"";
		return;
	}
}

void Sound::deinit()
{
	if (mSampleData == nullptr)
		return;

	stop();
	mSampleData = nullptr;
}

void Sound::play()
{
	if (!es_audio_sound_can_play(mState, mSampleData != nullptr, Settings::getInstance()->getBool("EnableSounds")))
		return;

	es_audio_sound_set_channel(mState, Audio::Mixer::getInstance().playSample(mSampleData));
}

bool Sound::isPlaying() const
{
	return es_audio_sound_is_playing(mState, nullptr,
	    [](void*, int32_t channel)
	    { return Audio::Mixer::getInstance().isVoicePlaying(channel); });
}

void Sound::stop()
{
	const int32_t channel = es_audio_sound_take_channel(mState);
	if (channel < 0)
		return;

	Audio::Mixer::getInstance().stopVoice(channel);
}
