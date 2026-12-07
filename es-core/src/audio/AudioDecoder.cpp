#include "audio/AudioDecoder.h"

#include "utils/StringUtil.h"
#include "utils/FileSystemUtil.h"

#include <algorithm>
#include <memory>
#include <string>

#include "audio_decoders/dr_libs/dr_mp3.h"
#include "audio_decoders/dr_libs/dr_wav.h"

// Private copy of dr_flac : libchdr (inside libcheevos) exports its own drflac_* symbols
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#define DRFLAC_API static
#define DR_FLAC_IMPLEMENTATION
#include "audio_decoders/dr_libs/dr_flac.h"
#pragma GCC diagnostic pop

#define STB_VORBIS_HEADER_ONLY
#include "audio_decoders/stb_vorbis/stb_vorbis.c"   // NOLINT

namespace Audio
{
	//////////////////////////////////////////////////////////////////////////
	// Decoders : each one reads interleaved float frames in its native format

	class Mp3Decoder : public Decoder
	{
		drmp3 mMp3;

	  public:
		bool init(const std::string& path)
		{
			if (!drmp3_init_file(&mMp3, path.c_str(), nullptr))
				return false;

			spec.channels = (int)mMp3.channels;
			spec.freq = (int)mMp3.sampleRate;
			return true;
		}
		~Mp3Decoder() override
		{
			drmp3_uninit(&mMp3);
		}
		size_t read(float* out, size_t frames) override
		{
			return (size_t)drmp3_read_pcm_frames_f32(&mMp3, frames, out);
		}
	};

	class FlacDecoder : public Decoder
	{
		drflac* mFlac = nullptr;

	  public:
		bool init(const std::string& path)
		{
			mFlac = drflac_open_file(path.c_str(), nullptr);
			if (mFlac == nullptr)
				return false;

			spec.channels = (int)mFlac->channels;
			spec.freq = (int)mFlac->sampleRate;
			return true;
		}
		~FlacDecoder() override
		{
			if (mFlac)
				drflac_close(mFlac);
		}
		size_t read(float* out, size_t frames) override
		{
			return (size_t)drflac_read_pcm_frames_f32(mFlac, frames, out);
		}
	};

	class WavDecoder : public Decoder
	{
		drwav mWav;
		bool mOpen = false;

	  public:
		bool init(const std::string& path)
		{
			mOpen = drwav_init_file(&mWav, path.c_str(), nullptr);
			if (!mOpen)
				return false;

			spec.channels = (int)mWav.channels;
			spec.freq = (int)mWav.sampleRate;
			return true;
		}
		~WavDecoder() override
		{
			if (mOpen)
				drwav_uninit(&mWav);
		}
		size_t read(float* out, size_t frames) override
		{
			return (size_t)drwav_read_pcm_frames_f32(&mWav, frames, out);
		}
	};

	class VorbisDecoder : public Decoder
	{
		stb_vorbis* mVorbis = nullptr;

	  public:
		bool init(const std::string& path)
		{
			int error = 0;
			mVorbis = stb_vorbis_open_filename(path.c_str(), &error, nullptr);
			if (mVorbis == nullptr)
				return false;

			stb_vorbis_info info = stb_vorbis_get_info(mVorbis);
			spec.channels = info.channels;
			spec.freq = (int)info.sample_rate;
			return true;
		}
		~VorbisDecoder() override
		{
			if (mVorbis)
				stb_vorbis_close(mVorbis);
		}
		size_t read(float* out, size_t frames) override
		{
			return (size_t)stb_vorbis_get_samples_float_interleaved(mVorbis, spec.channels, out, (int)(frames * spec.channels));
		}
	};

	template <typename T>
	static std::unique_ptr<Decoder> tryOpen(const std::string& path)
	{
		auto decoder = std::make_unique<T>();
		if (decoder->init(path) && decoder->spec.channels > 0 && decoder->spec.freq > 0)
			return decoder;

		return nullptr;
	}

	std::unique_ptr<Decoder> Decoder::open(const std::string& path)
	{
		const std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(path));

		std::unique_ptr<Decoder> decoder;
		if (ext == ".mp3")
			decoder = tryOpen<Mp3Decoder>(path);
		else if (ext == ".ogg" || ext == ".oga")
			decoder = tryOpen<VorbisDecoder>(path);
		else if (ext == ".flac")
			decoder = tryOpen<FlacDecoder>(path);
		else if (ext == ".wav")
			decoder = tryOpen<WavDecoder>(path);

		// Wrong or missing extension : probe every format
		if (!decoder)
			decoder = tryOpen<WavDecoder>(path);
		if (!decoder)
			decoder = tryOpen<VorbisDecoder>(path);
		if (!decoder)
			decoder = tryOpen<FlacDecoder>(path);
		if (!decoder)
			decoder = tryOpen<Mp3Decoder>(path);

		return decoder;
	}

}   // namespace Audio
