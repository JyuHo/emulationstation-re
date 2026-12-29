#pragma once
// How the components shared a picture or a font, and how all of them left the graphics card, before they did it in Rust:
// TextureResource::get(), Font::get() and the list of ResourceManager. Only used by shared_parity_tests.cpp.

#include <list>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

namespace OldShared
{
	class IReloadable
	{
	public:
		virtual ~IReloadable() = default;
		virtual bool unload() = 0;
		virtual void reload() = 0;
	};

	class ResourceManager
	{
	public:
		void addReloadable(std::weak_ptr<IReloadable> reloadable)
		{
			std::shared_ptr<ReloadableInfo> info = std::make_shared<ReloadableInfo>();
			info->data = std::move(reloadable);
			info->reload = false;
			info->locked = false;
			mReloadables.push_back(info);
		}

		void removeReloadable(const std::weak_ptr<IReloadable>& reloadable)
		{
			auto iter = mReloadables.cbegin();
			while (iter != mReloadables.cend())
			{
				std::shared_ptr<ReloadableInfo> info = *iter;

				if (!info->data.expired())
				{
					if (info->data.lock() == reloadable.lock())
					{
						info->locked = true;
						break;
					}

					iter++;
				}
				else
					iter = mReloadables.erase(iter);
			}
		}

		void unloadAll()
		{
			auto iter = mReloadables.cbegin();
			while (iter != mReloadables.cend())
			{
				std::shared_ptr<ReloadableInfo> info = *iter;

				if (!info->data.expired())
				{
					if (!info->locked)
						info->reload = info->data.lock()->unload();
					else
						info->locked = false;

					iter++;
				}
				else
					iter = mReloadables.erase(iter);
			}
		}

		void reloadAll()
		{
			auto iter = mReloadables.cbegin();
			while (iter != mReloadables.cend())
			{
				std::shared_ptr<ReloadableInfo> info = *iter;

				if (!info->data.expired())
				{
					if (info->reload)
					{
						info->data.lock()->reload();
						info->reload = false;
					}

					iter++;
				}
				else
					iter = mReloadables.erase(iter);
			}
		}

	private:
		class ReloadableInfo
		{
		public:
			std::weak_ptr<IReloadable> data;
			bool reload;
			bool locked;
		};

		std::list<std::shared_ptr<ReloadableInfo>> mReloadables;
	};

	// Open: what makes a picture. T has showIn(limit)
	template<typename T, typename Limit, typename Open>
	std::shared_ptr<T> getTexture(ResourceManager& resources, std::map<std::tuple<std::string, bool, bool, std::string>, std::weak_ptr<T>>& sTextureMap, const std::string& canonicalPath, bool tile, bool linear, bool asReloadable, const Limit* maxSize, const std::string& shareId, Open open)
	{
		if (canonicalPath.empty())
		{
			std::shared_ptr<T> texture = open();
			resources.addReloadable(texture);   // make sure we get properly deinitialized even though we do nothing on reinitialization
			return texture;
		}

		const std::tuple<std::string, bool, bool, std::string> key(canonicalPath, tile, linear, shareId);
		const auto found = sTextureMap.find(key);
		if (found != sTextureMap.cend())
		{
			if (auto texture = found->second.lock())
			{
				if (maxSize != nullptr)
					texture->showIn(*maxSize);

				return texture;
			}

			if (!asReloadable)
				sTextureMap.erase(found);
		}

		std::shared_ptr<T> texture = open();
		if (asReloadable)
		{
			sTextureMap[key] = texture;
			resources.addReloadable(texture);
		}

		return texture;
	}

	template<typename T, typename Open>
	std::shared_ptr<T> getFont(ResourceManager& resources, std::map<std::pair<std::string, int>, std::weak_ptr<T>>& openFonts, const std::string& file, int scaledSize, Open open)
	{
		std::weak_ptr<T>& known = openFonts[{ file, scaledSize }];
		std::shared_ptr<T> font = known.lock();
		if (font == nullptr)
		{
			font = open();
			known = font;
			resources.addReloadable(font);
		}
		return font;
	}
}   // namespace OldShared
