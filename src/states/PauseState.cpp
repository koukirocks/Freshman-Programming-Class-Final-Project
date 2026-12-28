#include "states/PauseState.hpp"
#include "states/LevelState.hpp"

#include "UIStyle.hpp"
#include "UITheme.hpp"

#include <SFML/Graphics.hpp>

PauseState::PauseState(AssetManager& assets, std::queue<StateRequest>& stateRequests)
    : State(assets, stateRequests),
      text(UITheme::makeText(assets, "PAUSED", 40, UITheme::text)),
      hintText(UITheme::makeText(assets, "PRESS ESC TO RESUME", 14, UITheme::mutedText))
{
    UITheme::centerText(text, {640.f, 166.f});
    UITheme::centerText(hintText, {640.f, 558.f});
    panel = UITheme::makePanel({420.f, 114.f}, {440.f, 492.f});

    Button resumeButton(
        sf::RectangleShape(),
        UITheme::accentHover,
        UITheme::accent,
        sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "RESUME", 24),
        assets
    );
    resumeButton.setPosition({640.f, 254.f});
    resumeButton.setSize({260.f, 54.f});
    resumeButton.setTextColor(UITheme::buttonText);
    buttons.push_back(resumeButton);

    Button settingsButton(
        sf::RectangleShape(),
        UITheme::secondaryButtonHover,
        UITheme::secondaryButton,
        sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "SETTINGS", 20),
        assets
    );
    settingsButton.setPosition({640.f, 328.f});
    settingsButton.setSize({260.f, 52.f});
    settingsButton.setSecondaryStyle();
    buttons.push_back(settingsButton);

    Button levelSelectButton(
        sf::RectangleShape(),
        UITheme::secondaryButtonHover,
        UITheme::secondaryButton,
        sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "LEVEL SELECT", 20),
        assets
    );
    levelSelectButton.setPosition({640.f, 402.f});
    levelSelectButton.setSize({260.f, 52.f});
    levelSelectButton.setSecondaryStyle();
    buttons.push_back(levelSelectButton);

    Button mainMenuButton(
        sf::RectangleShape(),
        UITheme::secondaryButtonHover,
        UITheme::secondaryButton,
        sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "MAIN MENU", 20),
        assets
    );
    mainMenuButton.setPosition({640.f, 476.f});
    mainMenuButton.setSize({260.f, 52.f});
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
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Push, StateID::LevelSelect));
        }
        else if (buttons[3].isHovered(mousePosition))
        {
            assets.playSound("assets/sounds/ui_back.wav", 82.f);
            LevelState::clearInstructionHistory();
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
    UIStyle::drawPanel(window, {{420.f, 114.f}, {440.f, 492.f}});
    UIStyle::drawDivider(window, 640.f, 202.f, 300.f);
    UIStyle::drawTextWithShadow(window, text);
    for (auto& button : buttons)
        button.render(window);
    UIStyle::drawTextWithShadow(window, hintText);
}
