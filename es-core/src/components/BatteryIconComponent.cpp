// Battery icon of the status bar. The level watcher drives the image, which
// switches between the in-charge, full, 75, 50, 25 and empty artwork, and the
// theme can override any of the six paths. The icon hides itself when the
// platform reports no battery or when battery display is disabled.

#include "components/BatteryIconComponent.h"
#include "Settings.h"
#include "es_rust_window.h"
#include "utils/RustText.h"
#include "watchers/BatteryLevelWatcher.h"
#include "resources/ResourceManager.h"

BatteryIconComponent::BatteryIconComponent(Window* window) : ImageComponent(window), mDirty(true)
{	
	mIncharge = ResourceManager::getInstance()->getResourcePath(":/battery/incharge.svg");
	mFull = ResourceManager::getInstance()->getResourcePath(":/battery/full.svg");
	mAt75 = ResourceManager::getInstance()->getResourcePath(":/battery/75.svg");
	mAt50 = ResourceManager::getInstance()->getResourcePath(":/battery/50.svg");
	mAt25 = ResourceManager::getInstance()->getResourcePath(":/battery/25.svg");
	mEmpty = ResourceManager::getInstance()->getResourcePath(":/battery/empty.svg");

	mBatteryInfo = Utils::Platform::BatteryInformation();	

	WatchersManager::getInstance()->RegisterNotify(this);

	BatteryLevelWatcher* watcher = WatchersManager::GetComponent<BatteryLevelWatcher>();
	if (watcher != nullptr)
		mBatteryInfo = watcher->getBatteryInfo();
}

BatteryIconComponent::~BatteryIconComponent()
{
	WatchersManager::getInstance()->UnregisterNotify(this);
}

void BatteryIconComponent::OnWatcherChanged(IWatcher* component)
{
	BatteryLevelWatcher* watcher = dynamic_cast<BatteryLevelWatcher*>(component);
	if (watcher != nullptr)
	{
		mBatteryInfo = watcher->getBatteryInfo();
		mDirty = true;
	}
}

void BatteryIconComponent::update(int deltaTime)
{
	ImageComponent::update(deltaTime);

	if (!mDirty)
		return;

	if (Settings::getInstance()->getString("ShowBattery").empty())
		mBatteryInfo.hasBattery = false;
	else
		mBatteryInfo = Utils::Platform::queryBatteryInformation();

	setVisible(mBatteryInfo.hasBattery); // Settings::getInstance()->getBool("ShowNetworkIndicator") && !Utils::Platform::queryIPAddress().empty());

	if (mBatteryInfo.hasBattery)
	{
		const EsText pictures[] = { Utils::RustText::view(mIncharge), Utils::RustText::view(mFull), Utils::RustText::view(mAt75), Utils::RustText::view(mAt50), Utils::RustText::view(mAt25), Utils::RustText::view(mEmpty) };
		const std::string txName = Utils::RustText::text(es_battery_picture(mBatteryInfo.level, mBatteryInfo.isCharging, pictures));

		setImage(txName);
	}

	mDirty = false;
}

void BatteryIconComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	ImageComponent::applyTheme(theme, view, element, properties);

	const ThemeData::ThemeElement* elem = theme->getElement(view, element, getThemeTypeName());
	if (!elem)
		return;

	if (elem->has("incharge") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("incharge")))
		mIncharge = elem->get<std::string>("incharge");

	if (elem->has("full") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("full")))
		mFull = elem->get<std::string>("full");

	if (elem->has("at75") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("at75")))
		mAt75 = elem->get<std::string>("at75");

	if (elem->has("at50") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("at50")))
		mAt50 = elem->get<std::string>("at50");

	if (elem->has("at25") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("at25")))
		mAt25 = elem->get<std::string>("at25");

	if (elem->has("empty") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("empty")))
		mEmpty = elem->get<std::string>("empty");
}

