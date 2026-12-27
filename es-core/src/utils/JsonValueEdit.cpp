// The changes of the values of a JSON document. Those of a missing value do nothing.

#include "utils/JsonValue.h"

#include "utils/RustText.h"

namespace Utils
{
	namespace Json
	{
		using RustText::view;

		Value Value::getOrAdd(std::string_view name) const
		{
			return exists() ? Value(mJson, es_json_get_or_add(mJson, mNode, view(name))) : Value();
		}

		Value Value::append() const
		{
			return exists() ? Value(mJson, es_json_push(mJson, mNode)) : Value();
		}

		void Value::setText(std::string_view text) const
		{
			if (exists())
				es_json_set_text(mJson, mNode, view(text));
		}

		void Value::setInteger(int64_t value) const
		{
			if (exists())
				es_json_set_integer(mJson, mNode, value);
		}

		void Value::setBoolean(bool value) const
		{
			if (exists())
				es_json_set_bool(mJson, mNode, value);
		}

		void Value::setArray() const
		{
			if (exists())
				es_json_set_array(mJson, mNode);
		}

		void Value::setObject() const
		{
			if (exists())
				es_json_set_object(mJson, mNode);
		}
	}   // namespace Json
}   // namespace Utils
