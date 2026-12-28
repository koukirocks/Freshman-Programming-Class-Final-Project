#include "states/SettingsState.hpp"

#include "GameSettings.hpp"
#include "UIStyle.hpp"
#include "UITheme.hpp"

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <cmath>
#include <string>

namespace
{
    constexpr float gameplayRowYs[4] = {447.f, 558.f, 669.f, 780.f};
    constexpr sf::FloatRect volumeTrackBounds{{1266.f, 774.f}, {186.f, 12.f}};
    constexpr sf::FloatRect volumeHitBounds{{1257.f, 750.f}, {204.f, 60.f}};
    Button makeTabButton(
        AssetManager& assets,
        const std::string& label,
        sf::Vector2f center,
        bool active
    )
    {
        Button button(
            sf::RectangleShape(),
            active ? UITheme::accentHover : UITheme::secondaryButtonHover,
            active ? UITheme::accent : UITheme::secondaryButton,
            sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), label, 24),
            assets
        );
        button.setPosition(center);
        button.setSize({324.f, 57.f});
        if (active)
        {
            button.setTextColor(UITheme::buttonText);
            button.setBorderColor(sf::Color(225, 248, 255));
        }
        else
        {
            button.setSecondaryStyle();
        }
        return button;
    }

    Button makePresetButton(
        AssetManager& assets,
        const std::string& label,
        sf::Vector2f center,
        bool active,
        sf::Color activeColor
    )
    {
        Button button(
            sf::RectangleShape(),
            active ? UITheme::accentHover : UITheme::secondaryButtonHover,
            active ? activeColor : UITheme::secondaryButton,
            sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), label, 26),
            assets
        );
        button.setPosition(center);
        button.setSize({255.f, 66.f});
        if (active)
        {
            button.setTextColor(UITheme::buttonText);
            button.setBorderColor(sf::Color(225, 248, 255));
        }
        else
        {
            button.setSecondaryStyle();
        }
        return button;
    }

    Button makeToggleButton(
        AssetManager& assets,
        const std::string& label,
        sf::Vector2f center,
        bool highlighted,
        sf::Color borderAccent = UITheme::accent
    )
    {
        Button button(
            sf::RectangleShape(),
            highlighted ? UITheme::accentHover : UITheme::secondaryButtonHover,
            highlighted ? UITheme::accent : UITheme::secondaryButton,
            sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), label, 26),
            assets
        );
        button.setPosition(center);
        button.setSize({315.f, 60.f});
        if (highlighted)
        {
            button.setTextColor(UITheme::buttonText);
            button.setBorderColor(borderAccent);
        }
        else
        {
            button.setSecondaryStyle();
        }
        return button;
    }

    Button makeKeyBindButton(
        AssetManager& assets,
        const std::string& label,
        sf::Vector2f center,
        bool listening,
        bool customized
    )
    {
        const sf::Color normalFill = listening
            ? UITheme::gold
            : UITheme::secondaryButton;
        const sf::Color hoverFill = listening
            ? sf::Color(255, 228, 128)
            : UITheme::secondaryButtonHover;

        Button button(
            sf::RectangleShape(),
            hoverFill,
            normalFill,
            sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), label, 20),
            assets
        );
        button.setPosition(center);
        button.setSize({153.f, 54.f});
        if (listening)
        {
            button.setTextColor(UITheme::buttonText);
            button.setBorderColor(sf::Color(255, 244, 190));
        }
        else
        {
            button.setSecondaryStyle();
            if (customized)
                button.setBorderColor(UITheme::gold);
        }
        return button;
    }

    std::string minimapModeLabel(GameSettings::MinimapMode mode)
    {
        switch (mode)
        {
            case GameSettings::MinimapMode::Off:
                return "OFF";
            case GameSettings::MinimapMode::TerrainOnly:
                return "TERRAIN";
            case GameSettings::MinimapMode::Full:
                return "FULL";
        }
        return "TERRAIN";
    }

    std::string minimapModeDescription(GameSettings::MinimapMode mode)
    {
        switch (mode)
        {
            case GameSettings::MinimapMode::Off:
                return "Disabled - classic blind 2D slice view";
            case GameSettings::MinimapMode::TerrainOnly:
                return "Shows all blocks, but lava and finish match default block colors";
            case GameSettings::MinimapMode::Full:
                return "Shows blocks with distinct colors for platforms, lava, and finish";
        }
        return "";
    }
}

SettingsState::SettingsState(AssetManager& assets, std::queue<StateRequest>& stateRequests)
    : State(assets, stateRequests),
      titleText(UITheme::makeText(assets, "SETTINGS", 51, UITheme::text)),
      presetSectionText(UITheme::makeText(assets, "DIFFICULTY PRESET", 21, UITheme::accent)),
      presetStatusText(UITheme::makeText(assets, "", 20, UITheme::gold)),
      keySectionText(UITheme::makeText(assets, "KEY BINDINGS", 21, UITheme::accent)),
      keyStatusText(UITheme::makeText(assets, "", 20, UITheme::mutedText)),
      keyReservedHintText(UITheme::makeText(assets, "ESC: Cancel  |  Supports L/R Mouse  |  Right-click ALT to clear", 18, UITheme::mutedText)),
      hintText(UITheme::makeText(assets, "ESC  BACK", 21, UITheme::mutedText)),
      volumeValueText(UITheme::makeText(assets, "100%", 26, UITheme::accent)),
      optionLabels{
          UITheme::makeText(assets, "TOP-DOWN RADAR", 28, UITheme::text),
          UITheme::makeText(assets, "ANGLE INDICATOR", 28, UITheme::text),
          UITheme::makeText(assets, "ROTATION FEEDBACK", 28, UITheme::text),
          UITheme::makeText(assets, "SOUND VOLUME", 28, UITheme::text)
      },
      optionDescriptions{
          UITheme::makeText(assets, "", 20, UITheme::mutedText),
          UITheme::makeText(assets, "Shows the compass dial and current facing angle", 20, UITheme::mutedText),
          UITheme::makeText(assets, "Shows pivot sweep indicator and blocked-wall flash", 20, UITheme::mutedText),
          UITheme::makeText(assets, "Adjusts music and sound effects volume", 20, UITheme::mutedText)
      },
      volumeDownButton(
          sf::RectangleShape(),
          UITheme::secondaryButtonHover,
          UITheme::secondaryButton,
          sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "-", 30),
          assets
      ),
      volumeUpButton(
          sf::RectangleShape(),
          UITheme::secondaryButtonHover,
          UITheme::secondaryButton,
          sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "+", 30),
          assets
      ),
      resetKeysButton(
          sf::RectangleShape(),
          UITheme::secondaryButtonHover,
          UITheme::secondaryButton,
          sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "RESET DEFAULTS", 27),
          assets
      ),
      backButton(
          sf::RectangleShape(),
          UITheme::secondaryButtonHover,
          UITheme::secondaryButton,
          sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "BACK", 28),
          assets
      )
{
    backdropDim = sf::RectangleShape(Display::virtualResolution);
    backdropDim.setFillColor(sf::Color(4, 8, 18, 210));

    UITheme::centerText(titleText, {960.f, 126.f});
    presetSectionText.setPosition({402.f, 249.f});
    keySectionText.setPosition({375.f, 255.f});
    keyReservedHintText.setPosition({960.f, 774.f});
    UITheme::centerText(keyReservedHintText, {960.f, 777.f});
    UITheme::centerText(hintText, {1476.f, 126.f});

    keyColumnHeaders.clear();
    const float headerXs[4] = {684.f, 852.f, 1284.f, 1452.f};
    const char* headerLabels[4] = {"PRIMARY", "ALT", "PRIMARY", "ALT"};
    for (int i = 0; i < 4; ++i)
    {
        sf::Text header = UITheme::makeText(assets, headerLabels[i], 16, UITheme::mutedText);
        UITheme::centerText(header, {headerXs[i], 306.f});
        keyColumnHeaders.push_back(std::move(header));
    }

    for (std::size_t i = 0; i < optionLabels.size(); ++i)
    {
        optionLabels[i].setPosition({402.f, gameplayRowYs[i] - 30.f});
        optionDescriptions[i].setPosition({402.f, gameplayRowYs[i] + 13.5f});
    }

    volumeDownButton.setPosition({1224.f, gameplayRowYs[3]});
    volumeDownButton.setSize({54.f, 54.f});
    volumeDownButton.setSecondaryStyle();

    volumeUpButton.setPosition({1491.f, gameplayRowYs[3]});
    volumeUpButton.setSize({54.f, 54.f});
    volumeUpButton.setSecondaryStyle();

    keyLabels.reserve(GameSettings::keyActionCount);
    for (std::size_t i = 0; i < GameSettings::keyActionCount; ++i)
    {
        const auto action = static_cast<GameSettings::KeyAction>(i);
        sf::Text label = UITheme::makeText(assets, GameSettings::actionLabel(action), 21, UITheme::text);
        const bool rightColumn = (i >= 4);
        const std::size_t row = rightColumn ? (i - 4) : i;
        const float y = 375.f + static_cast<float>(row) * 93.f - 13.5f;
        label.setPosition({rightColumn ? 975.f : 375.f, y});
        keyLabels.push_back(std::move(label));
    }

    resetKeysButton.setPosition({750.f, 924.f});
    resetKeysButton.setSize({345.f, 72.f});
    resetKeysButton.setSecondaryStyle();

    backButton.setSize({330.f, 72.f});
    backButton.setSecondaryStyle();

    rebuildControls();
}

void SettingsState::rebuildControls()
{
    tabButtons.clear();
    presetButtons.clear();
    optionButtons.clear();
    keyButtons.clear();

    tabButtons.push_back(makeTabButton(assets, "GAMEPLAY", {783.f, 189.f}, activeTab == Tab::Gameplay));
    tabButtons.push_back(makeTabButton(assets, "KEY CONFIG", {1137.f, 189.f}, activeTab == Tab::KeyConfig));

    backButton.setPosition({activeTab == Tab::KeyConfig ? 1170.f : 960.f, 924.f});

    const bool custom = GameSettings::isCustomPreset();
    const bool easyActive = !custom && GameSettings::difficulty == GameSettings::Difficulty::Easy;
    const bool normalActive = !custom && GameSettings::difficulty == GameSettings::Difficulty::Normal;
    const bool hardActive = !custom && GameSettings::difficulty == GameSettings::Difficulty::Hard;
    const bool extremeActive = !custom && GameSettings::difficulty == GameSettings::Difficulty::Extreme;

    presetButtons.push_back(makePresetButton(assets, "EASY", {532.5f, 324.f}, easyActive, sf::Color(88, 218, 180)));
    presetButtons.push_back(makePresetButton(assets, "NORMAL", {817.5f, 324.f}, normalActive, UITheme::accent));
    presetButtons.push_back(makePresetButton(assets, "HARD", {1102.5f, 324.f}, hardActive, UITheme::gold));
    presetButtons.push_back(makePresetButton(assets, "EXTREME", {1387.5f, 324.f}, extremeActive, UITheme::coral));

    if (custom)
    {
        presetStatusText.setString("CUSTOM");
        presetStatusText.setFillColor(UITheme::gold);
    }
    else if (easyActive)
    {
        presetStatusText.setString("GUIDED");
        presetStatusText.setFillColor(sf::Color(88, 218, 180));
    }
    else if (normalActive)
    {
        presetStatusText.setString("BALANCED");
        presetStatusText.setFillColor(UITheme::accent);
    }
    else if (hardActive)
    {
        presetStatusText.setString("ANGLE ONLY");
        presetStatusText.setFillColor(UITheme::gold);
    }
    else
    {
        presetStatusText.setString("NO HUD");
        presetStatusText.setFillColor(UITheme::coral);
    }
    const sf::FloatRect statusBounds = presetStatusText.getLocalBounds();
    presetStatusText.setOrigin({statusBounds.position.x + statusBounds.size.x, statusBounds.position.y});
    presetStatusText.setPosition({1518.f, 249.f});

    optionDescriptions[0].setString(minimapModeDescription(GameSettings::minimapMode));

    optionButtons.push_back(makeToggleButton(
        assets,
        minimapModeLabel(GameSettings::minimapMode),
        {1360.5f, gameplayRowYs[0]},
        GameSettings::minimapMode != GameSettings::MinimapMode::Off
    ));
    optionButtons.push_back(makeToggleButton(
        assets,
        GameSettings::showAngleIndicator ? "ON" : "OFF",
        {1360.5f, gameplayRowYs[1]},
        GameSettings::showAngleIndicator
    ));
    optionButtons.push_back(makeToggleButton(
        assets,
        GameSettings::showRotationFeedback ? "ON" : "OFF",
        {1360.5f, gameplayRowYs[2]},
        GameSettings::showRotationFeedback
    ));

    updateVolumeDisplay();

    const auto defaults = GameSettings::defaultKeyBindings();
    for (std::size_t i = 0; i < GameSettings::keyActionCount; ++i)
    {
        const auto action = static_cast<GameSettings::KeyAction>(i);
        const bool rightColumn = (i >= 4);
        const std::size_t row = rightColumn ? (i - 4) : i;
        const float y = 375.f + static_cast<float>(row) * 93.f;
        const float slotXs[GameSettings::keySlotsPerAction] = {
            rightColumn ? 1284.f : 684.f,
            rightColumn ? 1452.f : 852.f
        };

        for (std::size_t slot = 0; slot < GameSettings::keySlotsPerAction; ++slot)
        {
            const bool isListening = listeningBinding.has_value()
                && listeningBinding->action == action
                && listeningBinding->slot == slot;
            const GameSettings::InputBinding currentBinding = GameSettings::getBinding(action, slot);
            const bool isCustomized = currentBinding != defaults[i][slot];
            const std::string buttonText = isListening
                ? "PRESS / CLICK"
                : GameSettings::bindingLabel(currentBinding);

            keyButtons.push_back(makeKeyBindButton(
                assets,
                buttonText,
                {slotXs[slot], y},
                isListening,
                isCustomized
            ));
        }
    }

    if (listeningBinding.has_value())
    {
        keyStatusText.setString("PRESS KEY OR L/R MOUSE  |  ESC CANCEL");
        keyStatusText.setFillColor(UITheme::gold);
    }
    else if (GameSettings::hasCustomKeyBindings())
    {
        keyStatusText.setString("CUSTOM  |  CLICK TO REBIND");
        keyStatusText.setFillColor(UITheme::accent);
    }
    else
    {
        keyStatusText.setString("DEFAULT  |  CLICK TO REBIND");
        keyStatusText.setFillColor(UITheme::mutedText);
    }
    const sf::FloatRect keyStatusBounds = keyStatusText.getLocalBounds();
    keyStatusText.setOrigin({keyStatusBounds.position.x + keyStatusBounds.size.x, keyStatusBounds.position.y});
    keyStatusText.setPosition({1527.f, 255.f});

    if (GameSettings::hasCustomKeyBindings())
    {
        resetKeysButton.setSecondaryStyle();
        resetKeysButton.setBorderColor(UITheme::gold);
    }
    else
    {
        resetKeysButton.setLockedStyle();
    }
}

void SettingsState::updateVolumeDisplay()
{
    GameSettings::soundVolume = std::clamp(GameSettings::soundVolume, 0, 100);
    volumeValueText.setString(std::to_string(GameSettings::soundVolume) + "%");
    volumeValueText.setFillColor(GameSettings::soundVolume == 0 ? UITheme::coral : UITheme::accent);

    const sf::FloatRect bounds = volumeValueText.getLocalBounds();
    volumeValueText.setOrigin({
        bounds.position.x + bounds.size.x,
        bounds.position.y + bounds.size.y * 0.5f
    });
    volumeValueText.setPosition({1179.f, gameplayRowYs[3]});
}

void SettingsState::applyVolumeFromMouse(float mouseX)
{
    const float t = std::clamp(
        (mouseX - volumeTrackBounds.position.x) / volumeTrackBounds.size.x,
        0.f,
        1.f
    );
    GameSettings::soundVolume = static_cast<int>(std::lround(t * 100.f));
    assets.setMasterVolume(static_cast<float>(GameSettings::soundVolume));
    updateVolumeDisplay();
}

void SettingsState::processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window)
{
    if (!event.has_value())
        return;

    const auto syncRebuiltHover = [&](sf::Vector2f mousePos)
    {
        for (auto& button : tabButtons)
            button.syncHover(mousePos);
        if (activeTab == Tab::Gameplay)
        {
            for (auto& button : presetButtons)
                button.syncHover(mousePos);
            for (auto& button : optionButtons)
                button.syncHover(mousePos);
            volumeDownButton.syncHover(mousePos);
            volumeUpButton.syncHover(mousePos);
        }
        else
        {
            for (auto& button : keyButtons)
                button.syncHover(mousePos);
            resetKeysButton.syncHover(mousePos);
        }
        backButton.syncHover(mousePos);
    };

    if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>())
    {
        if (activeTab == Tab::KeyConfig && listeningBinding.has_value())
        {
            if (mousePressed->button == sf::Mouse::Button::Left
                || mousePressed->button == sf::Mouse::Button::Right)
            {
                assets.playSound("assets/sounds/ui_click.wav", 85.f);
                GameSettings::setBinding(
                    listeningBinding->action,
                    GameSettings::InputBinding::fromMouse(mousePressed->button),
                    listeningBinding->slot
                );
                GameSettings::saveKeyConfig();
                listeningBinding.reset();
                rebuildControls();
                syncRebuiltHover(Display::mousePosition(window));
                return;
            }
        }

        if (mousePressed->button == sf::Mouse::Button::Right)
        {
            if (activeTab == Tab::KeyConfig)
            {
                const sf::Vector2f mousePosition = Display::mousePosition(window);
                for (std::size_t i = 0; i < keyButtons.size(); ++i)
                {
                    const std::size_t slot = i % GameSettings::keySlotsPerAction;
                    if (slot > 0 && keyButtons[i].isHovered(mousePosition))
                    {
                        const auto action = static_cast<GameSettings::KeyAction>(i / GameSettings::keySlotsPerAction);
                        if (!GameSettings::getBinding(action, slot).isNone())
                        {
                            assets.playSound("assets/sounds/ui_back.wav", 80.f);
                            GameSettings::setBinding(action, GameSettings::InputBinding::none(), slot);
                            GameSettings::saveKeyConfig();
                            listeningBinding.reset();
                            rebuildControls();
                            syncRebuiltHover(mousePosition);
                        }
                        return;
                    }
                }
            }
            return;
        }
        if (mousePressed->button != sf::Mouse::Button::Left)
            return;

        const sf::Vector2f mousePosition = Display::mousePosition(window);

        if (tabButtons[0].isHovered(mousePosition))
        {
            assets.playSound("assets/sounds/ui_click.wav", 85.f);
            draggingVolumeSlider = false;
            if (activeTab != Tab::Gameplay || listeningBinding.has_value())
            {
                activeTab = Tab::Gameplay;
                listeningBinding.reset();
                rebuildControls();
                syncRebuiltHover(mousePosition);
            }
            return;
        }
        if (tabButtons[1].isHovered(mousePosition))
        {
            assets.playSound("assets/sounds/ui_click.wav", 85.f);
            draggingVolumeSlider = false;
            if (activeTab != Tab::KeyConfig || listeningBinding.has_value())
            {
                activeTab = Tab::KeyConfig;
                listeningBinding.reset();
                rebuildControls();
                syncRebuiltHover(mousePosition);
            }
            return;
        }

        if (backButton.isHovered(mousePosition))
        {
            assets.playSound("assets/sounds/ui_back.wav", 82.f);
            draggingVolumeSlider = false;
            GameSettings::saveSoundConfig();
            listeningBinding.reset();
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            return;
        }

        if (activeTab == Tab::Gameplay)
        {
            if (presetButtons[0].isHovered(mousePosition))
            {
                assets.playSound("assets/sounds/ui_click.wav", 85.f);
                GameSettings::applyDifficulty(GameSettings::Difficulty::Easy);
                GameSettings::difficultyChosen = true;
                rebuildControls();
                syncRebuiltHover(mousePosition);
            }
            else if (presetButtons[1].isHovered(mousePosition))
            {
                assets.playSound("assets/sounds/ui_click.wav", 85.f);
                GameSettings::applyDifficulty(GameSettings::Difficulty::Normal);
                GameSettings::difficultyChosen = true;
                rebuildControls();
                syncRebuiltHover(mousePosition);
            }
            else if (presetButtons[2].isHovered(mousePosition))
            {
                assets.playSound("assets/sounds/ui_click.wav", 85.f);
                GameSettings::applyDifficulty(GameSettings::Difficulty::Hard);
                GameSettings::difficultyChosen = true;
                rebuildControls();
                syncRebuiltHover(mousePosition);
            }
            else if (presetButtons[3].isHovered(mousePosition))
            {
                assets.playSound("assets/sounds/ui_click.wav", 85.f);
                GameSettings::applyDifficulty(GameSettings::Difficulty::Extreme);
                GameSettings::difficultyChosen = true;
                rebuildControls();
                syncRebuiltHover(mousePosition);
            }
            else if (optionButtons[0].isHovered(mousePosition))
            {
                assets.playSound("assets/sounds/ui_click.wav", 85.f);
                switch (GameSettings::minimapMode)
                {
                    case GameSettings::MinimapMode::Off:
                        GameSettings::minimapMode = GameSettings::MinimapMode::TerrainOnly;
                        break;
                    case GameSettings::MinimapMode::TerrainOnly:
                        GameSettings::minimapMode = GameSettings::MinimapMode::Full;
                        break;
                    case GameSettings::MinimapMode::Full:
                        GameSettings::minimapMode = GameSettings::MinimapMode::Off;
                        break;
                }
                GameSettings::difficultyChosen = true;
                rebuildControls();
                syncRebuiltHover(mousePosition);
            }
            else if (optionButtons[1].isHovered(mousePosition))
            {
                assets.playSound("assets/sounds/ui_click.wav", 85.f);
                GameSettings::showAngleIndicator = !GameSettings::showAngleIndicator;
                GameSettings::difficultyChosen = true;
                rebuildControls();
                syncRebuiltHover(mousePosition);
            }
            else if (optionButtons[2].isHovered(mousePosition))
            {
                assets.playSound("assets/sounds/ui_click.wav", 85.f);
                GameSettings::showRotationFeedback = !GameSettings::showRotationFeedback;
                GameSettings::difficultyChosen = true;
                rebuildControls();
                syncRebuiltHover(mousePosition);
            }
            else if (volumeDownButton.isHovered(mousePosition))
            {
                GameSettings::soundVolume = std::max(0, GameSettings::soundVolume - 10);
                assets.setMasterVolume(static_cast<float>(GameSettings::soundVolume));
                GameSettings::saveSoundConfig();
                updateVolumeDisplay();
                assets.playSound("assets/sounds/ui_click.wav", 85.f);
            }
            else if (volumeUpButton.isHovered(mousePosition))
            {
                GameSettings::soundVolume = std::min(100, GameSettings::soundVolume + 10);
                assets.setMasterVolume(static_cast<float>(GameSettings::soundVolume));
                GameSettings::saveSoundConfig();
                updateVolumeDisplay();
                assets.playSound("assets/sounds/ui_click.wav", 85.f);
            }
            else if (volumeHitBounds.contains(mousePosition))
            {
                draggingVolumeSlider = true;
                applyVolumeFromMouse(mousePosition.x);
            }
        }
        else
        {
            if (resetKeysButton.isHovered(mousePosition))
            {
                assets.playSound("assets/sounds/ui_back.wav", 82.f);
                GameSettings::resetKeyBindings();
                GameSettings::saveKeyConfig();
                listeningBinding.reset();
                rebuildControls();
                syncRebuiltHover(mousePosition);
                return;
            }

            for (std::size_t i = 0; i < keyButtons.size(); ++i)
            {
                if (keyButtons[i].isHovered(mousePosition))
                {
                    assets.playSound("assets/sounds/ui_click.wav", 85.f);
                    const auto clickedAction = static_cast<GameSettings::KeyAction>(i / GameSettings::keySlotsPerAction);
                    const std::size_t clickedSlot = i % GameSettings::keySlotsPerAction;
                    if (listeningBinding.has_value()
                        && listeningBinding->action == clickedAction
                        && listeningBinding->slot == clickedSlot)
                    {
                        listeningBinding.reset();
                    }
                    else
                    {
                        listeningBinding = ListeningBinding{clickedAction, clickedSlot};
                    }
                    rebuildControls();
                    syncRebuiltHover(mousePosition);
                    return;
                }
            }

            if (listeningBinding.has_value())
            {
                assets.playSound("assets/sounds/ui_back.wav", 78.f);
                listeningBinding.reset();
                rebuildControls();
                syncRebuiltHover(mousePosition);
            }
        }
    }
    else if (const auto* mouseMoved = event->getIf<sf::Event::MouseMoved>())
    {
        (void)mouseMoved;
        if (activeTab == Tab::Gameplay && draggingVolumeSlider)
            applyVolumeFromMouse(Display::mousePosition(window).x);
    }
    else if (const auto* mouseReleased = event->getIf<sf::Event::MouseButtonReleased>())
    {
        if (mouseReleased->button == sf::Mouse::Button::Left && draggingVolumeSlider)
        {
            draggingVolumeSlider = false;
            GameSettings::saveSoundConfig();
            assets.playSound("assets/sounds/ui_click.wav", 85.f);
        }
    }
    else if (const auto* keyPressed = event->getIf<sf::Event::KeyPressed>())
    {
        if (activeTab == Tab::KeyConfig && listeningBinding.has_value())
        {
            if (keyPressed->scancode == sf::Keyboard::Scan::Escape
                || keyPressed->code == sf::Keyboard::Key::Escape)
            {
                assets.playSound("assets/sounds/ui_back.wav", 82.f);
                listeningBinding.reset();
                rebuildControls();
                syncRebuiltHover(Display::mousePosition(window));
                return;
            }

            sf::Keyboard::Key boundKey = keyPressed->code;
            if (boundKey == sf::Keyboard::Key::Unknown
                && keyPressed->scancode != sf::Keyboard::Scan::Unknown)
            {
                boundKey = sf::Keyboard::localize(keyPressed->scancode);
            }

            if (boundKey != sf::Keyboard::Key::Unknown
                && boundKey != sf::Keyboard::Key::Escape)
            {
                assets.playSound("assets/sounds/ui_click.wav", 85.f);
                GameSettings::setBinding(
                    listeningBinding->action,
                    GameSettings::InputBinding::fromKey(boundKey),
                    listeningBinding->slot
                );
                GameSettings::saveKeyConfig();
                listeningBinding.reset();
                rebuildControls();
                syncRebuiltHover(Display::mousePosition(window));
            }
            return;
        }

        if (keyPressed->scancode == sf::Keyboard::Scan::Escape)
        {
            assets.playSound("assets/sounds/ui_back.wav", 82.f);
            draggingVolumeSlider = false;
            GameSettings::saveSoundConfig();
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
        }
    }
}

void SettingsState::update(float dt, sf::RenderWindow& window)
{
    (void)dt;
    const sf::Vector2f mousePosition = Display::mousePosition(window);
    for (auto& button : tabButtons)
        button.update(mousePosition);

    if (activeTab == Tab::Gameplay)
    {
        for (auto& button : presetButtons)
            button.update(mousePosition);
        for (auto& button : optionButtons)
            button.update(mousePosition);
        volumeDownButton.update(mousePosition);
        volumeUpButton.update(mousePosition);
        volumeSliderHovered = volumeHitBounds.contains(mousePosition);
        if (draggingVolumeSlider)
        {
            if (sf::Mouse::isButtonPressed(sf::Mouse::Button::Left))
                applyVolumeFromMouse(mousePosition.x);
            else
            {
                draggingVolumeSlider = false;
                GameSettings::saveSoundConfig();
            }
        }
    }
    else
    {
        for (auto& button : keyButtons)
            button.update(mousePosition);
        resetKeysButton.update(mousePosition);
    }

    backButton.update(mousePosition);
}

void SettingsState::render(sf::RenderWindow& window)
{
    const sf::View previousView = window.getView();
    Display::setView(window, Display::virtualCenter);

    window.draw(backdropDim);
    UIStyle::drawPanel(window, {{324.f, 78.f}, {1272.f, 924.f}});

    UIStyle::drawTextWithShadow(window, titleText);
    UIStyle::drawTextWithShadow(window, hintText);

    for (auto& button : tabButtons)
        button.render(window);

    UIStyle::drawDivider(window, 960.f, 237.f, 1116.f);

    if (activeTab == Tab::Gameplay)
    {
        UIStyle::drawTextWithShadow(window, presetSectionText);
        UIStyle::drawTextWithShadow(window, presetStatusText);

        for (auto& button : presetButtons)
            button.render(window);

        UIStyle::drawDivider(window, 960.f, 387.f, 1116.f);

        for (std::size_t i = 0; i < optionLabels.size(); ++i)
        {
            UIStyle::drawTextWithShadow(window, optionLabels[i]);
            UIStyle::drawTextWithShadow(window, optionDescriptions[i]);
        }
        for (auto& button : optionButtons)
            button.render(window);

        UIStyle::drawTextWithShadow(window, volumeValueText);
        volumeDownButton.render(window);
        volumeUpButton.render(window);

        const float ratio = static_cast<float>(GameSettings::soundVolume) / 100.f;
        const float fillWidth = volumeTrackBounds.size.x * ratio;

        sf::RectangleShape trackBg(volumeTrackBounds.size);
        trackBg.setPosition(volumeTrackBounds.position);
        trackBg.setFillColor(sf::Color(10, 20, 38, 235));
        trackBg.setOutlineThickness(1.f);
        trackBg.setOutlineColor(sf::Color(76, 201, 240, 110));
        window.draw(trackBg);

        if (fillWidth > 0.f)
        {
            sf::RectangleShape trackFill({fillWidth, volumeTrackBounds.size.y});
            trackFill.setPosition(volumeTrackBounds.position);
            trackFill.setFillColor((draggingVolumeSlider || volumeSliderHovered) ? UITheme::accentHover : UITheme::accent);
            window.draw(trackFill);
        }

        const float thumbRadius = (draggingVolumeSlider || volumeSliderHovered) ? 13.5f : 11.25f;
        sf::CircleShape thumb(thumbRadius);
        thumb.setOrigin({thumbRadius, thumbRadius});
        thumb.setPosition({
            volumeTrackBounds.position.x + fillWidth,
            volumeTrackBounds.position.y + volumeTrackBounds.size.y * 0.5f
        });
        thumb.setFillColor(UITheme::text);
        thumb.setOutlineThickness(3.f);
        thumb.setOutlineColor((draggingVolumeSlider || volumeSliderHovered) ? UITheme::accentHover : UITheme::accent);
        window.draw(thumb);
    }
    else
    {
        UIStyle::drawTextWithShadow(window, keySectionText);
        UIStyle::drawTextWithShadow(window, keyStatusText);

        for (auto& header : keyColumnHeaders)
            UIStyle::drawTextWithShadow(window, header);

        for (std::size_t i = 0; i < keyLabels.size(); ++i)
        {
            UIStyle::drawTextWithShadow(window, keyLabels[i]);
            for (std::size_t slot = 0; slot < GameSettings::keySlotsPerAction; ++slot)
                keyButtons[i * GameSettings::keySlotsPerAction + slot].render(window);
        }
        UIStyle::drawTextWithShadow(window, keyReservedHintText);
    }

    UIStyle::drawDivider(window, 960.f, 846.f, 1116.f);

    if (activeTab == Tab::KeyConfig)
        resetKeysButton.render(window);
    backButton.render(window);

    window.setView(previousView);
}
