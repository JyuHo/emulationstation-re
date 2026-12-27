#include "utils/JsonDocument.h"

#include "utils/RustText.h"

namespace Utils
{
	namespace Json
	{
		bool Document::parse(std::string_view text, std::string& error)
		{
			EsText message{};
			EsJson* document = es_json_parse(RustText::view(text), &message);
			const bool isRight = document != nullptr;
			if (!isRight)
				error = RustText::text(message);

			mDocument.reset(isRight ? document : es_json_new());
			return isRight;
		}

		bool Document::parse(std::string_view text)
		{
			std::string error;
			return parse(text, error);
		}

		Value Document::root() const
		{
			return Value(mDocument.get(), 0);
		}

		std::string Document::toString(int indentation) const
		{
			std::string text;
			es_json_to_text(mDocument.get(), 0, indentation, &text, RustText::append);
			return text;
		}
	}   // namespace Json
}   // namespace Utils
