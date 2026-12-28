#include "states/LevelCompleteState.hpp"
#include "states/LevelState.hpp"

#include "LevelProgress.hpp"
#include "UIStyle.hpp"
#include "UITheme.hpp"
#include "game/Level.hpp"

#include <SFML/Graphics.hpp>

#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace
{
    std::string formatTime(float seconds)
    {
        const int minutes = static_cast<int>(seconds) / 60;
        const int wholeSeconds = static_cast<int>(seconds) % 60;
        const int centiseconds = static_cast<int>(seconds * 100.f) % 100;

        std::ostringstream result;
        result << std::setfill('0') << std::setw(2) << minutes
               << ':' << std::setw(2) << wholeSeconds
               << '.' << std::setw(2) << centiseconds;
        return result.str();
    }

    std::string formatStandard(float seconds)
    {
        const int totalSeconds = static_cast<int>(seconds);
        const int minutes = totalSeconds / 60;
        const int remainingSeconds = totalSeconds % 60;

        if (minutes == 0)
            return std::to_string(remainingSeconds) + "s";
        if (remainingSeconds == 0)
            return std::to_string(minutes) + "m";
        return std::to_string(minutes) + "m"
            + std::to_string(remainingSeconds) + "s";
    }

    Button makeButton(
        AssetManager& assets,
        const std::string& label,
        sf::Vector2f position,
        bool primary
    )
    {
        Button button(
            sf::RectangleShape(),
            UITheme::accentHover,
            UITheme::accent,
            sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), label, primary ? 22u : 19u),
            assets
        );
        button.setPosition(position);
        button.setSize({270.f, primary ? 54.f : 50.f});
        if (primary)
            button.setTextColor(UITheme::buttonText);
        else
            button.setSecondaryStyle();
        return button;
    }
}

LevelCompleteState::LevelCompleteState(
    AssetManager& assets,
    std::queue<StateRequest>& stateRequests,
    int _levelIndex,
    float completionTime,
    int _stars
)
    : State(assets, stateRequests),
      text(UITheme::makeText(assets, "LEVEL COMPLETE", 38, UITheme::text)),
      timeLabel(UITheme::makeText(assets, "", 30, UITheme::accent)),
      bestTimeLabel(UITheme::makeText(assets, "", 18, UITheme::mutedText)),
      levelIndex(_levelIndex),
      stars(_stars),
      hasNextLevel(false),
      filledStars{
          sf::Sprite(assets.getTexture("assets/images/star_filled.png")),
          sf::Sprite(assets.getTexture("assets/images/star_filled.png")),
          sf::Sprite(assets.getTexture("assets/images/star_filled.png"))
      },
      emptyStars{
          sf::Sprite(assets.getTexture("assets/images/star_empty.png")),
          sf::Sprite(assets.getTexture("assets/images/star_empty.png")),
          sf::Sprite(assets.getTexture("assets/images/star_empty.png"))
      },
      sparkles(false, true)
{
    const auto levelFiles = getLevelFiles();
    if (levelIndex < 0 || levelIndex >= static_cast<int>(levelFiles.size()))
        throw std::out_of_range("Completed level does not exist");
    const auto unlockedLevels = LevelProgress::getUnlockedLevels(getLevelTypes(levelFiles));
    hasNextLevel = levelIndex + 1 < static_cast<int>(levelFiles.size())
        && unlockedLevels[static_cast<std::size_t>(levelIndex + 1)];

    const LevelData level = loadLevel(levelFiles[levelIndex]);

    backdropDim = sf::RectangleShape(Display::virtualResolution);
    backdropDim.setFillColor(sf::Color(4, 8, 18, 185));

    UITheme::centerText(text, {640.f, 88.f});

    timeLabel.setString("TIME   " + formatTime(completionTime));
    UITheme::centerText(timeLabel, {640.f, 162.f});

    bestTimeLabel.setString("BEST   " + formatTime(LevelProgress::getBestTime(levelIndex)));
    UITheme::centerText(bestTimeLabel, {640.f, 198.f});

    for (std::size_t star = 0; star < 3; ++star)
    {
        const sf::Vector2f center{
            640.f + 86.f * (static_cast<float>(star) - 1.f),
            266.f
        };
        filledStars[star].setOrigin({32.f, 32.f});
        emptyStars[star].setOrigin({32.f, 32.f});
        filledStars[star].setPosition(center);
        emptyStars[star].setPosition(center);
        filledStars[star].setScale({0.84f, 0.84f});
        emptyStars[star].setScale({0.84f, 0.84f});

        sf::Text standard = UITheme::makeText(
            assets,
            formatStandard(level.starTimes[2 - star]),
            15,
            (static_cast<int>(star) < stars) ? UITheme::gold : UITheme::mutedText
        );
        UITheme::centerText(standard, {center.x, 314.f});
        starStandards.push_back(std::move(standard));
    }

    panel = UITheme::makePanel({360.f, 40.f}, {560.f, 640.f});
    if (hasNextLevel)
    {
        buttons.push_back(makeButton(assets, "NEXT LEVEL", {640.f, 392.f}, true));
        buttons.push_back(makeButton(assets, "RETRY", {640.f, 464.f}, false));
        buttons.push_back(makeButton(assets, "LEVEL SELECT", {640.f, 536.f}, false));
        buttons.push_back(makeButton(assets, "MAIN MENU", {640.f, 608.f}, false));
    }
    else
    {
        buttons.push_back(makeButton(assets, "RETRY", {640.f, 398.f}, true));
        buttons.push_back(makeButton(assets, "LEVEL SELECT", {640.f, 472.f}, false));
        buttons.push_back(makeButton(assets, "MAIN MENU", {640.f, 546.f}, false));
    }
}

void LevelCompleteState::processEvent(
    const std::optional<sf::Event>& event,
    sf::RenderWindow& window
)
{
    if (!event.has_value())
        return;

    if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>())
    {
        if (mousePressed->button != sf::Mouse::Button::Left)
            return;

        const sf::Vector2f mousePosition = Display::mousePosition(window);
        if (hasNextLevel && buttons[0].isHovered(mousePosition))
        {
            assets.playSound("assets/sounds/ui_click.wav", 85.f);
            LevelState::clearInstructionHistory();
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(
                StateRequest::Type::Push,
                StateID::Level,
                levelIndex + 1
            ));
        }
        else if (buttons[hasNextLevel ? 1 : 0].isHovered(mousePosition))
        {
            assets.playSound("assets/sounds/ui_click.wav", 85.f);
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(
                StateRequest::Type::Push,
                StateID::Level,
                levelIndex
            ));
        }
        else if (buttons[hasNextLevel ? 2 : 1].isHovered(mousePosition))
        {
            assets.playSound("assets/sounds/ui_back.wav", 82.f);
            LevelState::clearInstructionHistory();
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Push, StateID::LevelSelect));
        }
        else if (buttons[hasNextLevel ? 3 : 2].isHovered(mousePosition))
        {
            assets.playSound("assets/sounds/ui_back.wav", 82.f);
            LevelState::clearInstructionHistory();
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Push, StateID::Menu));
        }
    }
}

void LevelCompleteState::update(float dt, sf::RenderWindow& window)
{
    sparkles.update(dt);
    const sf::Vector2f mousePosition = Display::mousePosition(window);
    for (auto& button : buttons)
        button.update(mousePosition);
}

void LevelCompleteState::render(sf::RenderWindow& window)
{
    window.draw(backdropDim);
    sparkles.renderParticlesOnly(window, Display::virtualResolution);

    UIStyle::drawPanel(window, {{360.f, 40.f}, {560.f, 640.f}}, UITheme::gold);
    UIStyle::drawDivider(window, 640.f, 122.f, 380.f, UITheme::gold);

    UIStyle::drawBadge(
        window,
        {{430.f, 138.f}, {420.f, 80.f}},
        sf::Color(16, 32, 58, 235),
        sf::Color(10, 20, 38, 240),
        sf::Color(76, 201, 240, 120)
    );

    UIStyle::drawTextWithShadow(window, text);
    UIStyle::drawTextWithShadow(window, timeLabel);
    UIStyle::drawTextWithShadow(window, bestTimeLabel);

    for (int star = 0; star < 3; ++star)
    {
        if (star < stars)
        {
            const sf::Vector2f pos = filledStars[star].getPosition();
            sf::CircleShape glow(32.f);
            glow.setOrigin({32.f, 32.f});
            glow.setPosition(pos);
            glow.setFillColor(sf::Color(255, 212, 82, 34));
            window.draw(glow, sf::RenderStates(sf::BlendAdd));
            window.draw(filledStars[star]);
        }
        else
        {
            window.draw(emptyStars[star]);
        }
    }

    for (auto& standard : starStandards)
        UIStyle::drawTextWithShadow(window, standard);

    UIStyle::drawDivider(window, 640.f, 344.f, 360.f, sf::Color(76, 201, 240, 140));

    for (auto& button : buttons)
        button.render(window);
}
