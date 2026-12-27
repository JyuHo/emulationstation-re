// The code that RommClient.cpp had before its JSON was read in Rust. Used by the parity tests only.
#include "reference/RommRecord.h"

namespace Romm::Old
{
	namespace Json
	{
		std::string str(const rapidjson::Value& obj, const char* key)
		{
			if (!obj.IsObject())
				return "";

			auto it = obj.FindMember(key);
			if (it == obj.MemberEnd() || !it->value.IsString())
				return "";

			return it->value.GetString();
		}

		long long integer(const rapidjson::Value& obj, const char* key, long long def)
		{
			if (!obj.IsObject())
				return def;

			auto it = obj.FindMember(key);
			if (it == obj.MemberEnd())
				return def;

			if (it->value.IsInt64())
				return it->value.GetInt64();

			if (it->value.IsUint64())
				return (long long)it->value.GetUint64();

			if (it->value.IsDouble())
				return (long long)it->value.GetDouble();

			return def;
		}

		double number(const rapidjson::Value& obj, const char* key, double def)
		{
			if (!obj.IsObject())
				return def;

			auto it = obj.FindMember(key);
			if (it == obj.MemberEnd() || !it->value.IsNumber())
				return def;

			return it->value.GetDouble();
		}

		bool boolean(const rapidjson::Value& obj, const char* key, bool def)
		{
			if (!obj.IsObject())
				return def;

			auto it = obj.FindMember(key);
			if (it == obj.MemberEnd() || !it->value.IsBool())
				return def;

			return it->value.GetBool();
		}

		std::string join(const rapidjson::Value& obj, const char* key, const std::string& separator)
		{
			if (!obj.IsObject())
				return "";

			auto it = obj.FindMember(key);
			if (it == obj.MemberEnd() || !it->value.IsArray())
				return "";

			std::string ret;
			for (auto& item : it->value.GetArray())
			{
				if (!item.IsString())
					continue;

				if (!ret.empty())
					ret += separator;

				ret += item.GetString();
			}

			return ret;
		}
	}   // namespace Json
}   // namespace Romm::Old
