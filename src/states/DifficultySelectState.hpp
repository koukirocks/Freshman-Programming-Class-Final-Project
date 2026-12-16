#pragma once

#include "GameSettings.hpp"
#include "State.hpp"
#include "UIStyle.hpp"
#include "objects/Button.hpp"

#include <SFML/Graphics.hpp>

#include <array>
#include <vector>

class DifficultySelectState : public State
{
private:
    UIStyle::AmbientBackdrop backdrop;
    sf::Text titleText;
    sf::Text subtitleText;
    sf::Text escHintText;

    GameSettings::Difficulty selectedDifficulty;
    std::vector<Button> cardButtons;
    std::array<sf::Text, 4> cardTags;
    std::array<sf::Text, 4> cardTitles;
    std::array<sf::Text, 4> cardBodies;
    std::array<sf::Text, 4> cardFooters;

    Button backButton;
    Button startButton;

    void rebuildCards();

public:
    DifficultySelectState(AssetManager& assets, std::queue<StateRequest>& stateRequests);
    void processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window) override;
    void update(float dt, sf::RenderWindow& window) override;
    void render(sf::RenderWindow& window) override;
};
