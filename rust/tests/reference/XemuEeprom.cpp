// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 the EmulationStation-RE contributors.

// Xbox EEPROM patch used when Xemu starts a game whose language differs from
// the one stored in the virtual console. The 256-byte image holds the language
// code at offset 0x90 and a checksum of the user settings section at 0x60; the
// patch writes the new code, recomputes the 32-bit sum with its carry and
// stores its complement. The image is read and rewritten atomically through a
// temporary file, keeping the permissions xemu gave it because the EEPROM
// contains the console's HDD key. Unknown languages leave the file untouched.

// The C++ code that es-utils/src/xbox.rs replaced.
#include "XemuEeprom.h"

#include <array>
#include <fstream>
#include <system_error>

namespace es::launcher::reference::xemu
{
	namespace
	{
		constexpr std::size_t eepromSize = 0x100;
		constexpr std::size_t languageOffset = 0x90;
		constexpr std::size_t userChecksumOffset = 0x60;
		constexpr std::size_t userSectionOffset = 0x64;
		constexpr std::size_t userSectionSize = 0x5C;

		using Eeprom = std::array<std::uint8_t, eepromSize>;

		std::uint32_t readLe32(const Eeprom& eeprom, std::size_t offset)
		{
			return static_cast<std::uint32_t>(eeprom[offset]) |
			    (static_cast<std::uint32_t>(eeprom[offset + 1]) << 8u) |
			    (static_cast<std::uint32_t>(eeprom[offset + 2]) << 16u) |
			    (static_cast<std::uint32_t>(eeprom[offset + 3]) << 24u);
		}

		void writeLe32(Eeprom& eeprom, std::size_t offset, std::uint32_t value)
		{
			eeprom[offset] = static_cast<std::uint8_t>(value);
			eeprom[offset + 1] = static_cast<std::uint8_t>(value >> 8u);
			eeprom[offset + 2] = static_cast<std::uint8_t>(value >> 16u);
			eeprom[offset + 3] = static_cast<std::uint8_t>(value >> 24u);
		}

		// The Xbox EEPROM checksum: a 32-bit sum with a 32-bit carry, then the
		// complement is stored. See xbox_eeprom_crc() in xemu's eeprom_generation.c.
		std::uint32_t checksum(const Eeprom& eeprom, std::size_t offset, std::size_t size)
		{
			std::uint32_t high = 0;
			std::uint32_t low = 0;
			for (std::size_t i = 0; i < size; i += 4)
			{
				const std::uint32_t value = readLe32(eeprom, offset + i);
				const std::uint64_t sum = (static_cast<std::uint64_t>(high) << 32u) | low;
				high = static_cast<std::uint32_t>((sum + value) >> 32u);
				low += value;
			}
			return high + low;
		}

		bool readEeprom(const std::filesystem::path& path, Eeprom& eeprom)
		{
			std::ifstream file(path, std::ios::binary);
			if (!file)
				return false;

			file.read(reinterpret_cast<char*>(eeprom.data()), eeprom.size());
			return file.gcount() == static_cast<std::streamsize>(eeprom.size());
		}

		bool writeEeprom(const std::filesystem::path& path, const Eeprom& eeprom)
		{
			std::error_code error;
			const auto permissions = std::filesystem::status(path, error).permissions();
			if (error)
				return false;

			std::filesystem::path temporary = path;
			temporary += ".tmp";

			{
				std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
				if (!file)
					return false;
				file.write(reinterpret_cast<const char*>(eeprom.data()), eeprom.size());
				if (!file)
				{
					std::filesystem::remove(temporary, error);
					return false;
				}
			}

			// The EEPROM holds the HDD key: keep the permissions xemu gave it.
			std::filesystem::permissions(temporary, permissions, error);
			if (error)
			{
				std::filesystem::remove(temporary, error);
				return false;
			}

			std::filesystem::rename(temporary, path, error);
			if (error)
			{
				std::filesystem::remove(temporary, error);
				return false;
			}
			return true;
		}
	}   // namespace

	std::uint32_t languageCode(std::string_view language)
	{
		if (language == "en")
			return 1;   // English
		if (language == "ja")
			return 2;   // Japanese
		if (language == "de")
			return 3;   // German
		if (language == "fr")
			return 4;   // French
		if (language == "es")
			return 5;   // Spanish
		if (language == "it")
			return 6;   // Italian
		if (language == "ko")
			return 7;   // Korean
		if (language == "zh")
			return 8;   // Chinese
		if (language == "pt")
			return 9;   // Portuguese
		return 0;       // auto, empty or unknown: keep the EEPROM as it is
	}

	bool patchEepromLanguage(const std::filesystem::path& eepromPath, std::string_view language)
	{
		const std::uint32_t code = languageCode(language);
		if (code == 0)
			return false;

		Eeprom eeprom{};
		if (!readEeprom(eepromPath, eeprom))
			return false;

		writeLe32(eeprom, languageOffset, code);
		writeLe32(eeprom, userChecksumOffset, ~checksum(eeprom, userSectionOffset, userSectionSize));
		return writeEeprom(eepromPath, eeprom);
	}
}   // namespace es::launcher::reference::xemu
