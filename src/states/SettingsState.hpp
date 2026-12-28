#pragma once

#include "GameSettings.hpp"
#include "State.hpp"
#include "objects/Button.hpp"

#include <SFML/Graphics.hpp>

#include <array>
#include <optional>
#include <vector>

class SettingsState : public State
{
private:
    enum class Tab
    {
        Gameplay,
        KeyConfig
    };

    struct ListeningBinding
    {
        GameSettings::KeyAction action;
        std::size_t slot;
    };

    Tab activeTab = Tab::Gameplay;
    std::optional<ListeningBinding> listeningBinding;
    bool draggingVolumeSlider = false;
    bool volumeSliderHovered = false;

    sf::RectangleShape backdropDim;
    sf::Text titleText;
    sf::Text presetSectionText;
    sf::Text presetStatusText;
    sf::Text keySectionText;
    sf::Text keyStatusText;
    sf::Text keyReservedHintText;
    std::vector<sf::Text> keyColumnHeaders;
    sf::Text hintText;
    sf::Text volumeValueText;

    std::array<sf::Text, 4> optionLabels;
    std::array<sf::Text, 4> optionDescriptions;
    std::vector<sf::Text> keyLabels;

    std::vector<Button> tabButtons;
    std::vector<Button> presetButtons;
    std::vector<Button> optionButtons;
    std::vector<Button> keyButtons;
    Button volumeDownButton;
    Button volumeUpButton;
    Button resetKeysButton;
    Button backButton;

    void rebuildControls();
    void updateVolumeDisplay();
    void applyVolumeFromMouse(float mouseX);

public:
    SettingsState(AssetManager& assets, std::queue<StateRequest>& stateRequests);
    void processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window) override;
    void update(float dt, sf::RenderWindow& window) override;
    void render(sf::RenderWindow& window) override;
};
