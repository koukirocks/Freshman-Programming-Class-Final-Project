#pragma once

#include "game/Level.hpp"

#include <algorithm>
#include <cstddef>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace LevelProgress
{
    // Set to true to unlock all levels from the start.
    inline constexpr bool unlockAllLevels = true;
    inline constexpr int maxUnclearedUnlocked = 3;

    inline std::unordered_map<int, int> bestStars;
    inline std::unordered_map<int, float> bestTimes;
    inline std::unordered_map<int, int> levelDeaths;
    inline std::unordered_set<int> clearedLevels;
    inline int currentLevelDeaths = 0;

    inline void recordDeath(int levelIndex = -1)
    {
        ++currentLevelDeaths;
        if (levelIndex >= 0)
            ++levelDeaths[levelIndex];
    }

    inline void resetCurrentLevelDeaths()
    {
        currentLevelDeaths = 0;
    }

    inline int getCurrentLevelDeaths()
    {
        return currentLevelDeaths;
    }

    inline int getLevelDeaths(int levelIndex)
    {
        const auto result = levelDeaths.find(levelIndex);
        return result == levelDeaths.end() ? 0 : result->second;
    }

    inline void markCleared(int levelIndex)
    {
        clearedLevels.insert(levelIndex);
    }

    inline bool isCleared(int levelIndex)
    {
        return clearedLevels.find(levelIndex) != clearedLevels.end();
    }

    inline std::vector<bool> getUnlockedLevels(const std::vector<LevelType>& levelTypes)
    {
        if (unlockAllLevels)
            return std::vector<bool>(levelTypes.size(), true);

        std::vector<bool> unlocked(levelTypes.size(), false);
        int unclearedUnlockedCount = 0;

        for (std::size_t index = 0; index < levelTypes.size(); ++index)
        {
            const int levelIndex = static_cast<int>(index);
            if (isCleared(levelIndex))
            {
                unlocked[index] = true;
                continue;
            }

            if (unclearedUnlockedCount < maxUnclearedUnlocked)
            {
                unlocked[index] = true;
                if (levelTypes[index] != LevelType::Hard)
                    ++unclearedUnlockedCount;
            }

            if (levelTypes[index] == LevelType::Tutorial)
                break;
        }

        return unlocked;
    }

    inline void recordStars(int levelIndex, int stars)
    {
        bestStars[levelIndex] = std::max(bestStars[levelIndex], stars);
    }

    inline int getStars(int levelIndex)
    {
        const auto result = bestStars.find(levelIndex);
        return result == bestStars.end() ? 0 : result->second;
    }

    inline void recordTime(int levelIndex, float time)
    {
        const auto result = bestTimes.find(levelIndex);
        if (result == bestTimes.end() || time < result->second)
            bestTimes[levelIndex] = time;
    }

    inline float getBestTime(int levelIndex)
    {
        const auto result = bestTimes.find(levelIndex);
        return result == bestTimes.end() ? 0.f : result->second;
    }
}
