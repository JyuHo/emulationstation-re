#pragma once

#include <string>
#include <vector>
#include <utility>

// The favorite songs of the user: the path and the name of each one
class FavoriteMusicManager
{
public:
  static FavoriteMusicManager& getInstance();
  static std::string getFavoriteMusicFilePath();
  static std::string getFavoriteMusicPath();
  static std::vector<std::pair<std::string, std::string>> loadFavoriteSongs(const std::string& favoritesFile);

  // True if the file has changed
  bool saveSongToFavorites(const std::string& path, const std::string& name);
  bool removeSongFromFavorites(const std::string& path, const std::string& name);

private:
  FavoriteMusicManager() = default;
  FavoriteMusicManager(const FavoriteMusicManager&) = delete;
  FavoriteMusicManager& operator=(const FavoriteMusicManager&) = delete;

  bool change(const std::string& path, const std::string& name, bool isFavorite);
};
