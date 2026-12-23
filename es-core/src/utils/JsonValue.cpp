// What a value of a JSON document is. JsonValueEdit.cpp has the functions that change it.

#include "utils/JsonValue.h"

#include "utils/RustText.h"

namespace Utils
{
	namespace Json
	{
		using RustText::view;

		Value::Value(EsJson* json, size_t node)
		    : mJson(json), mNode(node)
		{
		}

		EsJsonKind Value::kind() const
		{
			return mJson == nullptr ? ES_JSON_NULL : es_json_kind(mJson, mNode);
		}

		bool Value::exists() const
		{
			return mJson != nullptr;
		}

		bool Value::isNull() const
		{
			return exists() && kind() == ES_JSON_NULL;
		}

		bool Value::isBool() const
		{
			return kind() == ES_JSON_BOOL;
		}

		bool Value::isInteger() const
		{
			return kind() == ES_JSON_INTEGER;
		}

		bool Value::isNumber() const
		{
			const EsJsonKind type = kind();
			return type == ES_JSON_INTEGER || type == ES_JSON_LARGE || type == ES_JSON_FLOAT;
		}

		bool Value::isText() const
		{
			return kind() == ES_JSON_TEXT;
		}

		bool Value::isArray() const
		{
			return kind() == ES_JSON_ARRAY;
		}

		bool Value::isObject() const
		{
			return kind() == ES_JSON_OBJECT;
		}

		std::string Value::text(const std::string& fallback) const
		{
			return isText() ? RustText::text(es_json_text(mJson, mNode)) : fallback;
		}

		int64_t Value::integer(int64_t fallback) const
		{
			return isInteger() ? es_json_integer(mJson, mNode) : fallback;
		}

		double Value::number(double fallback) const
		{
			return isNumber() ? es_json_float(mJson, mNode) : fallback;
		}

		bool Value::boolean(bool fallback) const
		{
			return isBool() ? es_json_integer(mJson, mNode) != 0 : fallback;
		}

		std::string Value::name() const
		{
			return exists() ? RustText::text(es_json_name(mJson, mNode)) : "";
		}

		Value Value::operator[](std::string_view name) const
		{
			// 0 is the value that contains all the others, never one of an object
			const size_t node = exists() ? es_json_find(mJson, mNode, view(name)) : 0;
			return node == 0 ? Value() : Value(mJson, node);
		}

		size_t Value::size() const
		{
			return exists() ? es_json_count(mJson, mNode) : 0;
		}

		std::vector<Value> Value::children() const
		{
			std::vector<Value> values;
			const size_t count = size();
			values.reserve(count);
			for (size_t i = 0; i < count; ++i)
				values.emplace_back(mJson, es_json_child(mJson, mNode, i));
			return values;
		}
	}   // namespace Json
}   // namespace Utils
