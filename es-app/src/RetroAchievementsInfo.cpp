// The summary of a player, as the overview screen displays it.
#include "RetroAchievements.h"
#include "RetroAchievementsInfoRust.h"

RetroAchievementInfo RetroAchievements::toRetroAchivementInfo(UserSummary& ret)
{
	return retroAchievementsInfoFromRust(ret);
}
