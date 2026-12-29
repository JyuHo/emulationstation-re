#include "components/NetworkIconComponent.h"
#include "Settings.h"
#include "es_rust_status_icons.h"
#include "utils/RustText.h"
#include "watchers/NetworkStateWatcher.h"
#include "resources/ResourceManager.h"

NetworkIconComponent::NetworkIconComponent(Window* window)
    : ImageComponent(window), mState(es_network_icon_new())
{
	setVisible(false);

	WatchersManager::getInstance()->RegisterNotify(this);

	NetworkStateWatcher* watcher = WatchersManager::GetComponent<NetworkStateWatcher>();
	if (watcher != nullptr)
		es_network_icon_set_state(mState, watcher->isConnected(), watcher->isPlaneMode());
}

NetworkIconComponent::~NetworkIconComponent()
{
	WatchersManager::getInstance()->UnregisterNotify(this);
	es_network_icon_free(mState);
}

void NetworkIconComponent::OnWatcherChanged(IWatcher* component)
{
	NetworkStateWatcher* watcher = dynamic_cast<NetworkStateWatcher*>(component);
	if (watcher != nullptr)
		es_network_icon_set_state(mState, watcher->isConnected(), watcher->isPlaneMode());
}

void NetworkIconComponent::update(int deltaTime)
{
	ImageComponent::update(deltaTime);

	EsNetworkIconUpdate update = {};
	std::string picture;
	es_network_icon_update(mState, Settings::ShowNetworkIndicator(), &update, &picture, Utils::RustText::append);
	if (!update.updated)
		return;

	setVisible(update.visible);
	if (update.visible)
		setImage(picture);
}

void NetworkIconComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	ImageComponent::applyTheme(theme, view, element, properties);

	// "networkIcon" is the preferred theme property; "path" keeps the icon
	// compatible with themes that treat every image element the same way.
	const ThemeData::ThemeElement* elem = theme->getElement(view, element, getThemeTypeName());
	if (!elem)
		return;

	if (elem->has("networkIcon") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("networkIcon")))
		es_network_icon_set_network_path(mState, Utils::RustText::view(elem->get<std::string>("networkIcon")));
	else if (elem->has("path") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("path")))
		es_network_icon_set_network_path(mState, Utils::RustText::view(elem->get<std::string>("path")));

	// Airplane mode can use a dedicated icon and falls back to the normal one.
	if (elem->has("planemodeIcon") && ResourceManager::getInstance()->fileExists(elem->get<std::string>("planemodeIcon")))
		es_network_icon_set_planemode_path(mState, Utils::RustText::view(elem->get<std::string>("planemodeIcon")));
}
