#include "romm/RommJson.h"

#include "es_rust.h"
#include "utils/RustText.h"

namespace Romm
{
	namespace Json
	{
		using Utils::Json::Value;
		using Utils::RustText::append;
		using Utils::RustText::view;

		// The fields are read in Rust (es-utils/src/romm_json.rs): this file only passes the value and its key.
		std::string str(const Value& obj, const char* key)
		{
			std::string text;
			es_romm_json_str(obj.document(), obj.index(), view(key), &text, append);
			return text;
		}

		long long integer(const Value& obj, const char* key, long long def)
		{
			return es_romm_json_integer(obj.document(), obj.index(), view(key), def);
		}

		int smallInteger(const Value& obj, const char* key, int def)
		{
			return es_romm_json_small_integer(obj.document(), obj.index(), view(key), def);
		}

		double number(const Value& obj, const char* key, double def)
		{
			return es_romm_json_number(obj.document(), obj.index(), view(key), def);
		}

		bool boolean(const Value& obj, const char* key, bool def)
		{
			return es_romm_json_boolean(obj.document(), obj.index(), view(key), def);
		}

		std::string join(const Value& obj, const char* key, const std::string& separator)
		{
			std::string text;
			es_romm_json_join(obj.document(), obj.index(), view(key), view(separator), &text, append);
			return text;
		}

		std::string first(const Value& obj, const char* key)
		{
			std::string text;
			es_romm_json_first(obj.document(), obj.index(), view(key), &text, append);
			return text;
		}

		std::string escape(const std::string& s)
		{
			std::string ret;
			es_romm_escape(view(s), &ret, append);
			return ret;
		}
	}   // namespace Json
}   // namespace Romm
