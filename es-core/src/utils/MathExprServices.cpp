// What the functions of the expressions ask of C++: the disk, the time zone, the clock, the
// translations and the float formatting. The functions themselves are in Rust:
// rust/es-utils/src/expression/methods.rs.

#include <cstdint>
#include <ctime>
#include <string>

#include "LocaleES.h"
#include "Settings.h"
#include "es_rust_theme.h"
#include "utils/FileSystemUtil.h"
#include "utils/MathExprServices.h"
#include "utils/RustText.h"
#include "utils/TimeUtil.h"

namespace Utils
{
	namespace
	{
		bool expressionExists(EsText path) noexcept
		{
			return FileSystem::exists(RustText::text(path));
		}

		bool expressionIsDirectory(EsText path) noexcept
		{
			return FileSystem::isDirectory(RustText::text(path));
		}

		uint64_t expressionFileSize(EsText path) noexcept
		{
			return FileSystem::getFileSize(RustText::text(path));
		}

		void appendText(void* out, EsAppend append, const std::string& text) noexcept
		{
			append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
		}

		void expressionSizeText(uint64_t size, bool mega, void* out, EsAppend append) noexcept
		{
			const std::string text = mega ? FileSystem::megaBytesToString(static_cast<unsigned long>(size)) : FileSystem::kiloBytesToString(static_cast<unsigned long>(size));
			appendText(out, append, text);
		}

		void expressionTranslate(EsText text, void* out, EsAppend append) noexcept
		{
			const std::string source = RustText::text(text);
			appendText(out, append, _(source.c_str()));
		}

		int64_t expressionParseTime(EsText text, EsText format) noexcept
		{
			return static_cast<int64_t>(Time::stringToTime(RustText::text(text), RustText::text(format)));
		}

		void expressionFormatTime(int64_t time, EsText format, void* out, EsAppend append) noexcept
		{
			appendText(out, append, Time::timeToString(static_cast<time_t>(time), RustText::text(format)));
		}

		void expressionElapsedSince(int64_t time, void* out, EsAppend append) noexcept
		{
			appendText(out, append, Time::getElapsedSinceString(static_cast<time_t>(time)));
		}

		void expressionSystemDateFormat(void* out, EsAppend append) noexcept
		{
			appendText(out, append, Time::getSystemDateFormat());
		}

		void expressionSecondsToString(int64_t seconds, bool asTime, void* out, EsAppend append) noexcept
		{
			appendText(out, append, Time::secondsToString(static_cast<long>(seconds), asTime));
		}

		void expressionFormatFloat(float value, void* out, EsAppend append) noexcept
		{
			appendText(out, append, std::to_string(value));
		}
	}   // namespace

	EsExpressionMethodHost expressionMethodHost() noexcept
	{
		return {
			expressionExists,
			expressionIsDirectory,
			expressionFileSize,
			expressionSizeText,
			expressionTranslate,
			expressionParseTime,
			expressionFormatTime,
			expressionElapsedSince,
			expressionSystemDateFormat,
			expressionSecondsToString,
			expressionFormatFloat,
			Settings::ClockMode12(),
		};
	}
}   // namespace Utils
