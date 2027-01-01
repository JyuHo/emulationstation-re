// The host that gives SystemData to the property rules of Rust.
//
// The simple values of the system metadata stay here; the other callbacks are in
// SystemDataPropertyRules.cpp and SystemDataPropertyStats.cpp.
#include "SystemData.h"
#include "es_rust_system_data_properties.h"

namespace SystemDataProperties
{
	void systemPropertyLaunchCommand(void* context, void* system, void* out, EsAppend append);
	void systemPropertyGroup(void* context, void* system, void* out, EsAppend append);
	bool systemPropertyFlag(void* context, void* system, uint8_t flag);
	bool systemPropertyBoolSetting(void* context, void* system, EsText name);
	int32_t systemPropertyShowFlags(void* context, void* system);
	uint8_t systemPropertyThemeLogo(void* context, void* system, void* out, EsAppend append);
	void* systemPropertyFilterIndex(void* context, void* system);
	bool systemPropertyFilterFiltered(void* context, void* index);
	void systemPropertyFilterLabel(void* context, void* index, void* out, EsAppend append);
	bool systemPropertyIsCollectionsBundle(void* context, void* system);
	int32_t systemPropertyRootChildCount(void* context, void* system);
	size_t systemPropertyGroupChildCount(void* context, void* system);
	void* systemPropertyGameCountInfo(void* context, void* system);
	int32_t systemPropertyCountInfoNumber(void* context, void* info, uint8_t field);
	int64_t systemPropertyCountInfoPlayTime(void* context, void* info);
	void systemPropertyCountInfoText(void* context, void* info, uint8_t field, void* out, EsAppend append);
	int64_t systemPropertyToTime(void* context, EsText text);
	void systemPropertyFormatLocalDate(void* context, int64_t time, void* out, EsAppend append);
	void* systemPropertySystemBindable(void* context, void* system);
	void* systemPropertyRandomBindable(void* context, void* system);
}   // namespace SystemDataProperties

namespace
{
	void appendText(const std::string& text, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	SystemData* asSystem(void* system)
	{
		return static_cast<SystemData*>(system);
	}

	void systemPropertyName(void*, void* system, void* out, EsAppend append)
	{
		SystemData* data = asSystem(system);
		if (data != nullptr)
			appendText(data->getName(), out, append);
	}

	void systemPropertyFullName(void*, void* system, void* out, EsAppend append)
	{
		SystemData* data = asSystem(system);
		if (data != nullptr)
			appendText(data->getFullName(), out, append);
	}

	void systemPropertyManufacturer(void*, void* system, void* out, EsAppend append)
	{
		SystemData* data = asSystem(system);
		if (data != nullptr)
			appendText(data->getSystemMetadata().manufacturer, out, append);
	}

	void systemPropertyThemeFolder(void*, void* system, void* out, EsAppend append)
	{
		SystemData* data = asSystem(system);
		if (data != nullptr)
			appendText(data->getThemeFolder(), out, append);
	}

	int32_t systemPropertyReleaseYear(void*, void* system)
	{
		SystemData* data = asSystem(system);
		return data != nullptr ? data->getSystemMetadata().releaseYear : 0;
	}

	void systemPropertyHardwareType(void*, void* system, void* out, EsAppend append)
	{
		SystemData* data = asSystem(system);
		if (data != nullptr)
			appendText(data->getSystemMetadata().hardwareType, out, append);
	}
}   // namespace

namespace SystemDataProperties
{
	// Fields in the order of EsSystemPropertiesHost.
	const EsSystemPropertiesHost& systemPropertiesHost()
	{
		static const EsSystemPropertiesHost host = {
			nullptr,
			systemPropertyName,
			systemPropertyFullName,
			systemPropertyManufacturer,
			systemPropertyThemeFolder,
			systemPropertyReleaseYear,
			systemPropertyHardwareType,
			systemPropertyLaunchCommand,
			systemPropertyGroup,
			systemPropertyFlag,
			systemPropertyBoolSetting,
			systemPropertyShowFlags,
			systemPropertyThemeLogo,
			systemPropertyFilterIndex,
			systemPropertyFilterFiltered,
			systemPropertyFilterLabel,
			systemPropertyIsCollectionsBundle,
			systemPropertyRootChildCount,
			systemPropertyGroupChildCount,
			systemPropertyGameCountInfo,
			systemPropertyCountInfoNumber,
			systemPropertyCountInfoPlayTime,
			systemPropertyCountInfoText,
			systemPropertyToTime,
			systemPropertyFormatLocalDate,
			systemPropertySystemBindable,
			systemPropertyRandomBindable,
		};
		return host;
	}
}   // namespace SystemDataProperties
