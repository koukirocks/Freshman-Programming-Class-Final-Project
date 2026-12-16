#include "states/SettingsState.hpp"

#include "GameSettings.hpp"
#include "UIStyle.hpp"
#include "UITheme.hpp"

#include <SFML/Graphics.hpp>

#include <string>

namespace
{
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
            sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), label, 17),
            assets
        );
        button.setPosition(center);
        button.setSize({154.f, 48.f});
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
            sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), label, 17),
            assets
        );
        button.setPosition(center);
        button.setSize({210.f, 44.f});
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
      titleText(UITheme::makeText(assets, "SETTINGS", 36, UITheme::text)),
      presetSectionText(UITheme::makeText(assets, "DIFFICULTY PRESET", 14, UITheme::accent)),
      presetStatusText(UITheme::makeText(assets, "", 13, UITheme::gold)),
      hintText(UITheme::makeText(assets, "ESC  BACK", 14, UITheme::mutedText)),
      optionLabels{
          UITheme::makeText(assets, "TOP-DOWN RADAR", 19, UITheme::text),
          UITheme::makeText(assets, "ANGLE INDICATOR", 19, UITheme::text),
          UITheme::makeText(assets, "ROTATION FEEDBACK", 19, UITheme::text)
      },
      optionDescriptions{
          UITheme::makeText(assets, "", 13, UITheme::mutedText),
          UITheme::makeText(assets, "Shows the compass dial and current facing angle", 13, UITheme::mutedText),
          UITheme::makeText(assets, "Shows pivot sweep indicator and blocked-wall flash", 13, UITheme::mutedText)
      },
      backButton(
          sf::RectangleShape(),
          UITheme::secondaryButtonHover,
          UITheme::secondaryButton,
          sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "BACK", 19),
          assets
      )
{
    backdropDim = sf::RectangleShape(Display::virtualResolution);
    backdropDim.setFillColor(sf::Color(4, 8, 18, 210));

    UITheme::centerText(titleText, {640.f, 114.f});
    presetSectionText.setPosition({312.f, 166.f});
    UITheme::centerText(hintText, {940.f, 114.f});

    const float rowYs[3] = {338.f, 424.f, 510.f};
    for (std::size_t i = 0; i < 3; ++i)
    {
        optionLabels[i].setPosition({312.f, rowYs[i] - 20.f});
        optionDescriptions[i].setPosition({312.f, rowYs[i] + 10.f});
    }

    backButton.setPosition({640.f, 594.f});
    backButton.setSize({220.f, 48.f});
    backButton.setSecondaryStyle();

    rebuildControls();
}

void SettingsState::rebuildControls()
{
    presetButtons.clear();
    optionButtons.clear();

    const bool custom = GameSettings::isCustomPreset();
    const bool easyActive = !custom && GameSettings::difficulty == GameSettings::Difficulty::Easy;
    const bool normalActive = !custom && GameSettings::difficulty == GameSettings::Difficulty::Normal;
    const bool hardActive = !custom && GameSettings::difficulty == GameSettings::Difficulty::Hard;
    const bool extremeActive = !custom && GameSettings::difficulty == GameSettings::Difficulty::Extreme;

    presetButtons.push_back(makePresetButton(assets, "EASY", {385.f, 222.f}, easyActive, sf::Color(88, 218, 180)));
    presetButtons.push_back(makePresetButton(assets, "NORMAL", {555.f, 222.f}, normalActive, UITheme::accent));
    presetButtons.push_back(makePresetButton(assets, "HARD", {725.f, 222.f}, hardActive, UITheme::gold));
    presetButtons.push_back(makePresetButton(assets, "EXTREME", {895.f, 222.f}, extremeActive, UITheme::coral));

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
    presetStatusText.setPosition({962.f, 166.f});

    optionDescriptions[0].setString(minimapModeDescription(GameSettings::minimapMode));

    const float rowYs[3] = {338.f, 424.f, 510.f};
    optionButtons.push_back(makeToggleButton(
        assets,
        minimapModeLabel(GameSettings::minimapMode),
        {858.f, rowYs[0]},
        GameSettings::minimapMode != GameSettings::MinimapMode::Off
    ));
    optionButtons.push_back(makeToggleButton(
        assets,
        GameSettings::showAngleIndicator ? "ON" : "OFF",
        {858.f, rowYs[1]},
        GameSettings::showAngleIndicator
    ));
    optionButtons.push_back(makeToggleButton(
        assets,
        GameSettings::showRotationFeedback ? "ON" : "OFF",
        {858.f, rowYs[2]},
        GameSettings::showRotationFeedback
    ));
}

void SettingsState::processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window)
{
    if (!event.has_value())
        return;

    if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>())
    {
        if (mousePressed->button != sf::Mouse::Button::Left)
            return;

        const sf::Vector2f mousePosition = Display::mousePosition(window);
        if (presetButtons[0].isHovered(mousePosition))
        {
            GameSettings::applyDifficulty(GameSettings::Difficulty::Easy);
            GameSettings::difficultyChosen = true;
            rebuildControls();
        }
        else if (presetButtons[1].isHovered(mousePosition))
        {
            GameSettings::applyDifficulty(GameSettings::Difficulty::Normal);
            GameSettings::difficultyChosen = true;
            rebuildControls();
        }
        else if (presetButtons[2].isHovered(mousePosition))
        {
            GameSettings::applyDifficulty(GameSettings::Difficulty::Hard);
            GameSettings::difficultyChosen = true;
            rebuildControls();
        }
        else if (presetButtons[3].isHovered(mousePosition))
        {
            GameSettings::applyDifficulty(GameSettings::Difficulty::Extreme);
            GameSettings::difficultyChosen = true;
            rebuildControls();
        }
        else if (optionButtons[0].isHovered(mousePosition))
        {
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
        }
        else if (optionButtons[1].isHovered(mousePosition))
        {
            GameSettings::showAngleIndicator = !GameSettings::showAngleIndicator;
            GameSettings::difficultyChosen = true;
            rebuildControls();
        }
        else if (optionButtons[2].isHovered(mousePosition))
        {
            GameSettings::showRotationFeedback = !GameSettings::showRotationFeedback;
            GameSettings::difficultyChosen = true;
            rebuildControls();
        }
        else if (backButton.isHovered(mousePosition))
        {
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
        }
    }
    else if (const auto* keyPressed = event->getIf<sf::Event::KeyPressed>())
    {
        if (keyPressed->scancode == sf::Keyboard::Scan::Escape)
        {
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
        }
    }
}

void SettingsState::update(float dt, sf::RenderWindow& window)
{
    (void)dt;
    const sf::Vector2f mousePosition = Display::mousePosition(window);
    for (auto& button : presetButtons)
        button.update(mousePosition);
    for (auto& button : optionButtons)
        button.update(mousePosition);
    backButton.update(mousePosition);
}

void SettingsState::render(sf::RenderWindow& window)
{
    const sf::View previousView = window.getView();
    Display::setView(window, Display::virtualCenter);

    window.draw(backdropDim);
    UIStyle::drawPanel(window, {{256.f, 68.f}, {768.f, 580.f}});
    UIStyle::drawDivider(window, 640.f, 148.f, 640.f);
    UIStyle::drawDivider(window, 640.f, 276.f, 640.f);

    UIStyle::drawTextWithShadow(window, titleText);
    UIStyle::drawTextWithShadow(window, hintText);
    UIStyle::drawTextWithShadow(window, presetSectionText);
    UIStyle::drawTextWithShadow(window, presetStatusText);

    for (auto& button : presetButtons)
        button.render(window);

    for (std::size_t i = 0; i < 3; ++i)
    {
        UIStyle::drawTextWithShadow(window, optionLabels[i]);
        UIStyle::drawTextWithShadow(window, optionDescriptions[i]);
    }
    for (auto& button : optionButtons)
        button.render(window);

    UIStyle::drawDivider(window, 640.f, 554.f, 640.f);
    backButton.render(window);

    window.setView(previousView);
}
