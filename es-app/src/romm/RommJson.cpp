#include "romm/RommJson.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <utility>

namespace Romm
{
	namespace Json
	{
		using Utils::Json::Value;

		// Up to the first zero, that nothing in ES can show or put in a path
		static std::string shown(const Value& value)
		{
			const std::string text = value.text();
			return text.substr(0, text.find('\0'));
		}

		std::string str(const Value& obj, const char* key)
		{
			return shown(obj[key]);
		}

		long long integer(const Value& obj, const char* key, long long def)
		{
			const Value value = obj[key];
			if (value.isInteger())
				return value.integer();

			// The limits are powers of two, that a double holds exactly
			const double number = value.number(static_cast<double>(def));
			const bool fits = number >= -0x1p63 && number < 0x1p63;
			return value.isNumber() && fits ? static_cast<long long>(number) : def;
		}

		int smallInteger(const Value& obj, const char* key, int def)
		{
			const long long value = integer(obj, key, def);
			return std::in_range<int>(value) ? static_cast<int>(value) : def;
		}

		double number(const Value& obj, const char* key, double def)
		{
			return obj[key].number(def);
		}

		bool boolean(const Value& obj, const char* key, bool def)
		{
			return obj[key].boolean(def);
		}

		std::string join(const Value& obj, const char* key, const std::string& separator)
		{
			const Value list = obj[key];
			if (!list.isArray())
				return "";

			std::string ret;
			for (const Value& item : list.children())
			{
				if (!item.isText())
					continue;

				if (!ret.empty())
					ret += separator;

				ret += shown(item);
			}

			return ret;
		}

		std::string first(const Value& obj, const char* key)
		{
			const Value list = obj[key];
			return list.isArray() && list.size() > 0 ? shown(list.children().front()) : "";
		}

		std::string escape(const std::string& s)
		{
			std::string ret;
			es_romm_escape(Utils::RustText::view(s), &ret, Utils::RustText::append);
			return ret;
		}
	}   // namespace Json
}   // namespace Romm
