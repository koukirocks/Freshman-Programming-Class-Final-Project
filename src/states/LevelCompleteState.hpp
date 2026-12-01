#pragma once

#include "State.hpp"
#include "UIStyle.hpp"
#include "objects/Button.hpp"

#include <array>
#include <string>
#include <vector>

class LevelCompleteState : public State
{
private:
    sf::Text text;
    std::vector<Button> buttons;
    std::vector<sf::Text> starStandards;
    sf::RectangleShape panel;
    sf::RectangleShape backdropDim;
    sf::Text timeLabel;
    sf::Text bestTimeLabel;
    int levelIndex;
    int stars;
    bool hasNextLevel;
    std::array<sf::Sprite, 3> filledStars;
    std::array<sf::Sprite, 3> emptyStars;
    UIStyle::AmbientBackdrop sparkles;

public:
    LevelCompleteState(
        AssetManager& assets,
        std::queue<StateRequest>& stateRequests,
        int levelIndex,
        float completionTime,
        int stars
    );
    void processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window) override;
    void update(float dt, sf::RenderWindow& window) override;
    void render(sf::RenderWindow& window) override;
};
