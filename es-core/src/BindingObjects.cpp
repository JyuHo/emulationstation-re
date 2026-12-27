#include "BindingObjects.h"

#include "BindingManager.h"
#include "LocaleES.h"
#include "es_rust_theme.h"
#include "utils/MathExprCall.h"
#include "utils/RustText.h"

namespace
{
	void give(const std::string& text, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	void getKind(void* object, void* out, EsAppend append) noexcept
	{
		give(static_cast<IBindable*>(object)->getBindableTypeName(), out, append);
	}

	void* getParent(void* object) noexcept
	{
		return static_cast<IBindable*>(object)->getBindableParent();
	}

	void getProperty(void* object, EsText name, EsBindingProperty* property, void* out, EsAppend append) noexcept
	{
		const BindableProperty value = static_cast<IBindable*>(object)->getProperty(Utils::RustText::text(name));
		switch (value.type)
		{
		case BindablePropertyType::String:
		case BindablePropertyType::Path:
			property->kind = value.type == BindablePropertyType::Path ? ES_BINDING_PATH : ES_BINDING_TEXT;
			give(value.s, out, append);
			break;
		case BindablePropertyType::Int:
			property->kind = ES_BINDING_INTEGER;
			property->integer = value.i;
			break;
		case BindablePropertyType::Float:
			property->kind = ES_BINDING_NUMBER;
			property->number = value.f;
			break;
		case BindablePropertyType::Bool:
			property->kind = ES_BINDING_BOOL;
			property->isTrue = value.b;
			break;
		case BindablePropertyType::Bindable:
			property->kind = ES_BINDING_OBJECT;
			property->object = value.bindable;
			break;
		default:
			break;
		}
	}

	void getWord(uint8_t word, void* out, EsAppend append) noexcept
	{
		if (word == 0)
			give(_("YES"), out, append);
		else if (word == 1)
			give(_("NO"), out, append);
		else
			give(word == 2 ? _("Unknown") : _("None"), out, append);
	}

	constexpr EsBindingObjects objects{ getKind, getParent, getProperty, getWord, Utils::callMethod };
}   // namespace

EsBinder makeBinder(IBindable* shown, bool fillsBlanks)
{
	return { &objects, shown, getGlobalBinding(), getSettingsBinding(), fillsBlanks };
}
