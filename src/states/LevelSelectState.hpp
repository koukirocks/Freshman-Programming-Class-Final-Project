#pragma once

#include "State.hpp"
#include "UIStyle.hpp"
#include "game/Level.hpp"
#include "objects/Button.hpp"

#include <array>
#include <queue>
#include <vector>

class LevelSelectState : public State
{
public:
    std::vector<Button> buttons;
    std::vector<Button> navigationButtons;
    std::vector<sf::Text> texts;
    std::vector<std::array<sf::Sprite, 3>> filledStars;
    std::vector<std::array<sf::Sprite, 3>> emptyStars;
    std::vector<sf::Sprite> sprites;
    sf::RectangleShape panel;

private:
    UIStyle::AmbientBackdrop backdrop;
    std::vector<sf::FloatRect> cardBounds;
    std::vector<sf::Text> stageTags;
    std::vector<sf::Text> stageNumbers;
    std::vector<sf::Text> bestTimes;
    std::vector<sf::Text> deathCounts;
    std::vector<sf::Vector2f> skullCenters;
    std::vector<int> levelDeathValues;
    std::vector<sf::Text> lockedLabels;
    std::vector<bool> unlockedLevels;
    std::vector<LevelType> levelTypes;
    sf::Text totalStarsText;
    sf::Sprite totalStarIcon;
    int maxTotalStars = 0;

    float scrollOffset = 0.f;
    float targetScrollOffset = 0.f;
    float maxScrollOffset = 0.f;
    float totalContentHeight = 0.f;
    bool draggingScrollbar = false;
    float scrollbarDragGrabOffset = 0.f;

    void setScrollFromThumbTop(float thumbTop);
    sf::FloatRect getScrollbarTrackBounds() const;
    sf::FloatRect getScrollbarThumbBounds() const;

public:
    LevelSelectState(AssetManager& assets, std::queue<StateRequest>& stateRequests);
    void processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window) override;
    void update(float dt, sf::RenderWindow& window) override;
    void render(sf::RenderWindow& window) override;
};
