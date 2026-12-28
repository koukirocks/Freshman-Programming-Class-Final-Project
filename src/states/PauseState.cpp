#include "states/PauseState.hpp"
#include "states/LevelState.hpp"

#include "LevelProgress.hpp"
#include "UIStyle.hpp"
#include "UITheme.hpp"

#include <SFML/Graphics.hpp>

PauseState::PauseState(AssetManager& assets, std::queue<StateRequest>& stateRequests)
    : State(assets, stateRequests),
      text(UITheme::makeText(assets, "PAUSED", 60, UITheme::text)),
      hintText(UITheme::makeText(assets, "PRESS ESC TO RESUME", 21, UITheme::mutedText))
{
    UITheme::centerText(text, {960.f, 249.f});
    UITheme::centerText(hintText, {960.f, 837.f});
    panel = UITheme::makePanel({630.f, 171.f}, {660.f, 738.f});

    Button resumeButton(
        sf::RectangleShape(),
        UITheme::accentHover,
        UITheme::accent,
        sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "RESUME", 36),
        assets
    );
    resumeButton.setPosition({960.f, 381.f});
    resumeButton.setSize({390.f, 81.f});
    resumeButton.setTextColor(UITheme::buttonText);
    buttons.push_back(resumeButton);

    Button settingsButton(
        sf::RectangleShape(),
        UITheme::secondaryButtonHover,
        UITheme::secondaryButton,
        sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "SETTINGS", 30),
        assets
    );
    settingsButton.setPosition({960.f, 492.f});
    settingsButton.setSize({390.f, 78.f});
    settingsButton.setSecondaryStyle();
    buttons.push_back(settingsButton);

    Button levelSelectButton(
        sf::RectangleShape(),
        UITheme::secondaryButtonHover,
        UITheme::secondaryButton,
        sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "LEVEL SELECT", 30),
        assets
    );
    levelSelectButton.setPosition({960.f, 603.f});
    levelSelectButton.setSize({390.f, 78.f});
    levelSelectButton.setSecondaryStyle();
    buttons.push_back(levelSelectButton);

    Button mainMenuButton(
        sf::RectangleShape(),
        UITheme::secondaryButtonHover,
        UITheme::secondaryButton,
        sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "MAIN MENU", 30),
        assets
    );
    mainMenuButton.setPosition({960.f, 714.f});
    mainMenuButton.setSize({390.f, 78.f});
    mainMenuButton.setSecondaryStyle();
    buttons.push_back(mainMenuButton);

    BG = sf::RectangleShape(Display::virtualResolution);
    BG.setFillColor(sf::Color(4, 8, 18, 175));
}

void PauseState::processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window)
{
    if (!event.has_value())
        return;

    if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>())
    {
        if (mousePressed->button != sf::Mouse::Button::Left)
            return;

        const sf::Vector2f mousePosition = Display::mousePosition(window);
        if (buttons[0].isHovered(mousePosition))
        {
            assets.playSound("assets/sounds/ui_click.wav", 85.f);
            assets.setMusicDucking(1.f);
            stateRequests.push(
                StateRequest(StateRequest::Type::Pop, StateID::Null)
            );
        }
        else if (buttons[1].isHovered(mousePosition))
        {
            assets.playSound("assets/sounds/ui_click.wav", 85.f);
            stateRequests.push(StateRequest(StateRequest::Type::Push, StateID::Settings));
        }
        else if (buttons[2].isHovered(mousePosition))
        {
            assets.playSound("assets/sounds/ui_back.wav", 82.f);
            LevelState::clearInstructionHistory();
            LevelProgress::resetCurrentLevelDeaths();
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Push, StateID::LevelSelect));
        }
        else if (buttons[3].isHovered(mousePosition))
        {
            assets.playSound("assets/sounds/ui_back.wav", 82.f);
            LevelState::clearInstructionHistory();
            LevelProgress::resetCurrentLevelDeaths();
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Push, StateID::Menu));
        }
    }
    if (const auto* keyPressed = event->getIf<sf::Event::KeyPressed>())
    {
        if (keyPressed->scancode == sf::Keyboard::Scan::Escape)
        {
            assets.playSound("assets/sounds/ui_back.wav", 82.f);
            assets.setMusicDucking(1.f);
            stateRequests.push(
                StateRequest(StateRequest::Type::Pop, StateID::Null)
            );
        }
    }
}

void PauseState::update(float dt, sf::RenderWindow& window)
{
    (void)dt;
    assets.setMusicDucking(0.35f);
    const sf::Vector2f mousePosition = Display::mousePosition(window);
    for (auto& button : buttons)
        button.update(mousePosition);
}

void PauseState::render(sf::RenderWindow& window)
{
    window.draw(BG);
    UIStyle::drawPanel(window, {{630.f, 171.f}, {660.f, 738.f}});
    UIStyle::drawDivider(window, 960.f, 303.f, 450.f);
    UIStyle::drawTextWithShadow(window, text);
    for (auto& button : buttons)
        button.render(window);
    UIStyle::drawTextWithShadow(window, hintText);
}
