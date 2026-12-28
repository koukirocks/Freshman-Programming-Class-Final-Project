#include "states/InstructState.hpp"

#include "UIStyle.hpp"
#include "UITheme.hpp"

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace
{
    constexpr float uiScale = 1.5f;
}

InstructState::InstructState(
    AssetManager& assets,
    std::queue<StateRequest>& stateRequests,
    int levelIndex
)
    : State(assets, stateRequests),
      assets(assets),
      text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "", 1),
      headerText(UITheme::makeText(assets, "", 21, UITheme::accent)),
      skipHintText(UITheme::makeText(assets, "ESC  SKIP", 21, UITheme::mutedText)),
      currentInstruction(0)
{
    const auto levelFiles = getLevelFiles();
    if (levelIndex < 0 || levelIndex >= static_cast<int>(levelFiles.size()))
        throw std::out_of_range("Selected level does not exist");

    const LevelData level = loadLevel(levelFiles[levelIndex]);
    instructions = level.instructions;

    BG = sf::RectangleShape(Display::virtualResolution);
    BG.setFillColor(sf::Color(4, 8, 18, 165));
    panel = UITheme::makePanel({210.f, 78.f}, {1500.f, 873.f});

    UITheme::centerText(skipHintText, {1572.f, 120.f});
    showInstruction();
}

void InstructState::showInstruction()
{
    const LevelInstructionData& instruction = instructions[currentInstruction];
    headerText.setString(
        "GUIDE   " + std::to_string(currentInstruction + 1)
        + " / " + std::to_string(instructions.size())
    );
    UITheme::centerText(headerText, {366.f, 120.f});

    const unsigned int scaledTextSize = static_cast<unsigned int>(
        std::lround(static_cast<float>(instruction.textSize) * uiScale)
    );
    text.setString(sf::String::fromUtf8(
        instruction.text.begin(),
        instruction.text.end()
    ));
    text.setCharacterSize(scaledTextSize);
    text.setFillColor(UITheme::text);
    text.setStyle(sf::Text::Bold);
    text.setPosition(instruction.textPosition * uiScale);

    buttons.clear();
    Button nextButton(
        sf::RectangleShape(),
        UITheme::accentHover,
        UITheme::accent,
        sf::Text(
            assets.getFont("assets/fonts/NotoSansSC.ttf"),
            sf::String::fromUtf8(
                instruction.buttonText.begin(),
                instruction.buttonText.end()
            ),
            std::min(scaledTextSize, 42u)
        ),
        assets
    );
    nextButton.setPosition(instruction.buttonPosition * uiScale);
    nextButton.setSize(instruction.buttonSize * uiScale);
    nextButton.setTextColor(UITheme::buttonText);
    buttons.push_back(nextButton);
}

void InstructState::processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window)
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
            if (++currentInstruction < instructions.size())
            {
                showInstruction();
                for (auto& b : buttons)
                    b.syncHover(mousePosition);
            }
            else
            {
                assets.setMusicDucking(1.f);
                stateRequests.push(
                    StateRequest(StateRequest::Type::Pop, StateID::Null)
                );
            }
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
        else if (keyPressed->scancode == sf::Keyboard::Scan::Enter
            || keyPressed->scancode == sf::Keyboard::Scan::Space)
        {
            assets.playSound("assets/sounds/ui_click.wav", 85.f);
            if (++currentInstruction < instructions.size())
            {
                showInstruction();
                for (auto& b : buttons)
                    b.syncHover(Display::mousePosition(window));
            }
            else
            {
                assets.setMusicDucking(1.f);
                stateRequests.push(
                    StateRequest(StateRequest::Type::Pop, StateID::Null)
                );
            }
        }
    }
}

void InstructState::update(float dt, sf::RenderWindow& window)
{
    (void)dt;
    assets.setMusicDucking(0.6f);
    const sf::Vector2f mousePosition = Display::mousePosition(window);
    for (auto& button : buttons)
        button.update(mousePosition);
}

void InstructState::render(sf::RenderWindow& window)
{
    window.draw(BG);
    UIStyle::drawPanel(window, {{210.f, 78.f}, {1500.f, 873.f}});

    UIStyle::drawBadge(
        window,
        {{252.f, 99.f}, {228.f, 42.f}},
        sf::Color(18, 38, 68, 235),
        sf::Color(12, 24, 46, 240),
        sf::Color(76, 201, 240, 150)
    );
    UIStyle::drawBadge(
        window,
        {{1485.f, 99.f}, {174.f, 42.f}},
        sf::Color(14, 28, 52, 220),
        sf::Color(10, 20, 38, 230),
        sf::Color(76, 201, 240, 90)
    );

    UIStyle::drawTextWithShadow(window, headerText);
    UIStyle::drawTextWithShadow(window, skipHintText);
    UIStyle::drawTextWithShadow(window, text);
    UIStyle::drawDivider(window, 960.f, 744.f, 1260.f);
    for (auto& button : buttons)
        button.render(window);
}
