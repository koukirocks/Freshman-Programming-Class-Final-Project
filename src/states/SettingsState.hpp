#pragma once

#include "State.hpp"
#include "objects/Button.hpp"

#include <SFML/Graphics.hpp>

#include <array>
#include <vector>

class SettingsState : public State
{
private:
    sf::RectangleShape backdropDim;
    sf::Text titleText;
    sf::Text presetSectionText;
    sf::Text presetStatusText;
    sf::Text hintText;

    std::array<sf::Text, 3> optionLabels;
    std::array<sf::Text, 3> optionDescriptions;

    std::vector<Button> presetButtons;
    std::vector<Button> optionButtons;
    Button backButton;

    void rebuildControls();

public:
    SettingsState(AssetManager& assets, std::queue<StateRequest>& stateRequests);
    void processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window) override;
    void update(float dt, sf::RenderWindow& window) override;
    void render(sf::RenderWindow& window) override;
};
