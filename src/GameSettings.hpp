#pragma once

namespace GameSettings
{
    enum class Difficulty
    {
        Easy,
        Normal,
        Hard,
        Extreme
    };

    enum class MinimapMode
    {
        Off,
        TerrainOnly,
        Full
    };

    inline Difficulty difficulty = Difficulty::Normal;
    inline bool difficultyChosen = false;
    inline MinimapMode minimapMode = MinimapMode::TerrainOnly;
    inline bool showAngleIndicator = true;
    inline bool showRotationFeedback = true;

    inline void applyDifficulty(Difficulty preset)
    {
        difficulty = preset;
        switch (preset)
        {
            case Difficulty::Easy:
                minimapMode = MinimapMode::Full;
                showAngleIndicator = true;
                showRotationFeedback = true;
                break;
            case Difficulty::Normal:
                minimapMode = MinimapMode::TerrainOnly;
                showAngleIndicator = true;
                showRotationFeedback = true;
                break;
            case Difficulty::Hard:
                minimapMode = MinimapMode::Off;
                showAngleIndicator = true;
                showRotationFeedback = false;
                break;
            case Difficulty::Extreme:
                minimapMode = MinimapMode::Off;
                showAngleIndicator = false;
                showRotationFeedback = false;
                break;
        }
    }

    inline bool matchesPreset(Difficulty preset)
    {
        switch (preset)
        {
            case Difficulty::Easy:
                return minimapMode == MinimapMode::Full
                    && showAngleIndicator
                    && showRotationFeedback;
            case Difficulty::Normal:
                return minimapMode == MinimapMode::TerrainOnly
                    && showAngleIndicator
                    && showRotationFeedback;
            case Difficulty::Hard:
                return minimapMode == MinimapMode::Off
                    && showAngleIndicator
                    && !showRotationFeedback;
            case Difficulty::Extreme:
                return minimapMode == MinimapMode::Off
                    && !showAngleIndicator
                    && !showRotationFeedback;
        }
        return false;
    }

    inline bool isCustomPreset()
    {
        return !matchesPreset(difficulty);
    }
}
