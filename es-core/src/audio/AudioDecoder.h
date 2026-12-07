#pragma once
#ifndef ES_CORE_AUDIO_AUDIO_DECODER_H
#define ES_CORE_AUDIO_AUDIO_DECODER_H

#include <SDL3/SDL_audio.h>

#include <cstddef>
#include <memory>
#include <string>

namespace Audio
{
	// Streaming decoder for one audio file. read() returns interleaved float
	// frames in the decoder's native channel count and sample rate (reported in
	// spec) and returns 0 once the file is exhausted.
	class Decoder
	{
	  public:
		virtual ~Decoder() = default;
		virtual size_t read(float* out, size_t frames) = 0;

		SDL_AudioSpec spec{ SDL_AUDIO_F32, 0, 0 };

		static std::unique_ptr<Decoder> open(const std::string& path);
	};
}   // namespace Audio

#endif   // ES_CORE_AUDIO_AUDIO_DECODER_H
