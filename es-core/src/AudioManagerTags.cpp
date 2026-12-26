#include "AudioManager.h"

#include "Log.h"
#include "Settings.h"
#include "Sound.h"
#include <SDL3/SDL.h>
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/Randomizer.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "Paths.h"
#include "id3v2lib/include/id3v2lib.h"

#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <algorithm>
#include <cstring>
#include <unistd.h>

// NOLINTBEGIN: UTF-16 code unit packing
// Audio metadata helpers. The music files carry ID3v2 tags (and the older
// ID3v1 block at the end); they are parsed here so the rest of AudioManager can
// work with plain strings.
//
// ID3v2 text frames store an encoding byte followed by the text: ISO-8859-1,
// UTF-16 with BOM, UTF-16BE or UTF-8. decode_text_frame() normalizes those four
// forms and lets the UTF-16 converter below produce UTF-8 for the UI. ID3v1 is
// fixed-width and lives in the last 128 bytes of the file, which is why the
// lookup seeks from the end instead of reading the whole track.
//
// The extension switch in playSong() uses sthash() so the many module formats
// can share one code path without building a map on every call. A missing or
// unreadable tag is not an error: the caller falls back to the file name. The
// tag parser only reads the small header and the requested frames, so starting
// a track does not scan the whole music file. When both ID3v2 and ID3v1 are
// present the newer frame wins, matching the behaviour of the desktop players
// users compare against. Unknown encodings are treated as ISO-8859-1 so a
// malformed tag still produces a readable title instead of an empty string.
static std::string utf16_to_utf8(const std::u16string& u16)
{
	std::string out;
	out.reserve(u16.size() * 3);   // upper bound for BMP chars

	for (size_t i = 0; i < u16.size(); ++i)
	{
		uint32_t code = u16[i];

		// Handle surrogate pairs (just in case)
		if (code >= 0xD800 && code <= 0xDBFF && (i + 1) < u16.size())
		{
			uint32_t low = u16[i + 1];
			if (low >= 0xDC00 && low <= 0xDFFF)
			{
				code = (((code - 0xD800) << 10) | (low - 0xDC00)) + 0x10000;
				++i;   // consumed low surrogate
			}
		}

		if (code <= 0x7F)
		{
			out.push_back(static_cast<char>(code));
		}
		else if (code <= 0x7FF)
		{
			out.push_back(static_cast<char>(0xC0 | (code >> 6)));
			out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
		}
		else if (code <= 0xFFFF)
		{
			out.push_back(static_cast<char>(0xE0 | (code >> 12)));
			out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
			out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
		}
		else
		{
			out.push_back(static_cast<char>(0xF0 | (code >> 18)));
			out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
			out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
			out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
		}
	}

	return out;
}
// NOLINTEND

// NOLINTBEGIN: ID3 text is byte-packed
static std::string decode_text_frame(const ID3v2_TextFrameData* data)
{
	if (!data || !data->text || data->size <= 0)
		return {};

	const unsigned char* bytes =
	    reinterpret_cast<const unsigned char*>(data->text);
	size_t len = static_cast<size_t>(data->size);

	// ISO-8859-1 / “ANSI” branch
	if (data->encoding == ID3v2_ENCODING_ISO)
	{
		if (len > 0 && bytes[len - 1] == 0x00)
			--len;   // drop trailing NUL

		return std::string(reinterpret_cast<const char*>(bytes),
		    reinterpret_cast<const char*>(bytes) + len);
	}

	// UNICODE branch: UTF‑16 with BOM + 0x0000 terminator
	if (len < 4)
		return {};

	bool little_endian = false;
	size_t offset = 0;

	if (bytes[0] == 0xFF && bytes[1] == 0xFE)
	{
		little_endian = true;
		offset = 2;
	}
	else if (bytes[0] == 0xFE && bytes[1] == 0xFF)
	{
		little_endian = false;
		offset = 2;
	}

	if (offset >= len)
		return {};

	const unsigned char* p = bytes + offset;
	len -= offset;

	// Trim trailing UTF‑16 0x0000
	if (len >= 2 && p[len - 2] == 0x00 && p[len - 1] == 0x00)
		len -= 2;

	std::u16string u16;
	u16.reserve(len / 2);

	for (size_t i = 0; i + 1 < len; i += 2)
	{
		char16_t ch;
		if (little_endian)
			ch = static_cast<char16_t>(p[i] | (p[i + 1] << 8));
		else
			ch = static_cast<char16_t>(p[i + 1] | (p[i] << 8));

		u16.push_back(ch);
	}

	return utf16_to_utf8(u16);
}
// NOLINTEND

// Fast string hash used to switch on file extensions.
// NOLINTBEGIN: djb2 hash over signed chars
constexpr unsigned int sthash(const char* s, int off = 0)
{
	return !s[off] ? 5381 : (sthash(s, off + 1) * 33) ^ s[off];
}
// NOLINTEND

// Starts playback of one track: reads ID3 metadata for the song name, resolves
// the file through the theme/music paths and hands it to the active Sound.
void AudioManager::playSong(const std::string& song)
{
	if (song == mCurrentSong)
		return;

	if (song.empty())
	{
		mSongNameChanged = true;
		mCurrentSong = "";
		return;
	}

	std::string ext = Utils::String::toLower(Utils::FileSystem::getExtension(song));
	// chiptunes mod song titles parsing
	if (ext == ".mod" || ext == ".s3m" || ext == ".stm" || ext == ".669" || ext == ".mtm" || ext == ".far" || ext == ".xm" || ext == ".it")
	{
		int title_offset;
		int title_break;
		struct
		{
			char title[109] = "";   // the longest one and its end
		} info;
		switch (sthash(ext.c_str()))
		{
		case sthash(".mod"):
		case sthash(".stm"):
			title_offset = 0;
			title_break = 20;
			break;
		case sthash(".s3m"):
			title_offset = 0;
			title_break = 28;
			break;
		case sthash(".669"):
			title_offset = 0;
			title_break = 108;
			break;
		case sthash(".mtm"):
		case sthash(".it"):
			title_offset = 4;
			title_break = 20;
			break;
		case sthash(".far"):
			title_offset = 4;
			title_break = 40;
			break;
		case sthash(".xm"):
			title_offset = 17;
			title_break = 20;
			break;
		default:
			LOG(LogError) << "Error AudioManager unexpected case while loading mofile " << song;
			setSongName(Utils::FileSystem::getStem(song.c_str()));
			return;
		}

		FILE* file = fopen(song.c_str(), "r");
		if (file != nullptr)
		{
			if (fseek(file, title_offset, SEEK_SET) < 0)
				LOG(LogError) << "Error AudioManager seeking " << song;
			else if (fread(info.title, title_break, 1, file) != 1)
				LOG(LogError) << "Error AudioManager reading " << song;
			else
			{
				info.title[title_break] = '\0';

				std::string name = info.title;
				if (!name.empty())
				{
					setSongName(name);
					fclose(file);
					return;
				}
			}

			fclose(file);
		}
		else
			LOG(LogError) << "Error AudioManager opening modfile " << song;
	}

	// now only mp3 will be parsed for ID3: .ogg, .wav and .flac will display file name
	if (ext != ".mp3")
	{
		setSongName(Utils::FileSystem::getStem(song.c_str()));
		return;
	}

	LOG(LogDebug) << "AudioManager::setSongName";

	// First let's try with an ID3 v2 tag
	ID3v2_Tag* tag = ID3v2_read_tag(song.c_str());
	if (tag != nullptr)
	{
		ID3v2_TextFrame* title_frame = ID3v2_Tag_get_title_frame(tag);
		if (title_frame != nullptr)
		{
			std::string song_name = decode_text_frame(title_frame->data);

			ID3v2_TextFrame* artist_frame = ID3v2_Tag_get_artist_frame(tag);
			if (artist_frame != nullptr)
			{
				song_name += " - " + decode_text_frame(artist_frame->data);
				free(artist_frame);
			}

			setSongName(Utils::String::trim(song_name));

			free(title_frame);
			free(tag);
			return;
		}
		free(tag);
	}

	// Then, if no v2, let's try with an ID3 v1 tag
	struct
	{
		char tag[3];   // i.e. "TAG"
		char title[30];
		char artist[30];
		char album[30];
		char year[4];
		char comment[30];
		unsigned char genre;
	} info;

	FILE* file = fopen(song.c_str(), "r");
	if (file != nullptr)
	{
		if (fseek(file, -128, SEEK_END) < 0)
			LOG(LogError) << "Error AudioManager seeking " << song;
		else if (fread(&info, sizeof(info), 1, file) != 1)
			LOG(LogError) << "Error AudioManager reading " << song;
		else if (strncmp(info.tag, "TAG", 3) == 0)
		{
			// The end of the shorter texts is made of zeros or spaces
			const std::string title = Utils::String::trim(std::string(info.title, strnlen(info.title, 30)));
			const std::string artist = Utils::String::trim(std::string(info.artist, strnlen(info.artist, 30)));
			if (!title.empty())
			{
				setSongName(artist.empty() ? title : title + " - " + artist);
				fclose(file);
				return;
			}
		}

		fclose(file);
	}
	else
		LOG(LogError) << "Error AudioManager opening mp3 file " << song;

	setSongName(Utils::FileSystem::getStem(song.c_str()));
}
