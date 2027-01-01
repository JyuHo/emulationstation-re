#include "SystemData.h"

#include "es_rust_system_data_properties.h"
#include "utils/RustText.h"

namespace SystemDataProperties
{
	const EsSystemPropertiesHost& systemPropertiesHost();
}

// The rules of the properties are in Rust (rust/es-utils/src/system_data_properties.rs).
BindableProperty SystemData::getProperty(const std::string& name)
{
	std::string text;
	const EsSystemProperty value = es_system_property(&SystemDataProperties::systemPropertiesHost(), this, Utils::RustText::view(name), &text, Utils::RustText::append);

	switch (value.kind)
	{
	case ES_SYSTEM_PROPERTY_STRING:
		return BindableProperty(text, BindablePropertyType::String);
	case ES_SYSTEM_PROPERTY_PATH:
		return BindableProperty(text, BindablePropertyType::Path);
	case ES_SYSTEM_PROPERTY_INT:
		return BindableProperty(static_cast<int>(value.integer));
	case ES_SYSTEM_PROPERTY_FLOAT:
		return BindableProperty(value.number);
	case ES_SYSTEM_PROPERTY_BOOL:
		return BindableProperty(value.boolean);
	case ES_SYSTEM_PROPERTY_BINDABLE:
		return BindableProperty(static_cast<IBindable*>(value.bindable));
	default:
		return BindableProperty::Null;
	}
}

IBindable* SystemData::getRandomBindable()
{
	if (mBindableRandom == nullptr)
		mBindableRandom = new BindableRandom(this);

	return mBindableRandom;
}
