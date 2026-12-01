#include "states/LevelSelectState.hpp"

#include "AssetManager.hpp"
#include "LevelProgress.hpp"
#include "UIStyle.hpp"
#include "UITheme.hpp"
#include "game/Level.hpp"
#include "objects/Button.hpp"

#include <SFML/Graphics.hpp>

#include <iomanip>
#include <sstream>
#include <string>

namespace
{
    std::string formatBestTime(float seconds)
    {
        if (seconds <= 0.f)
            return "--:--.--";

        const int minutes = static_cast<int>(seconds) / 60;
        const int wholeSeconds = static_cast<int>(seconds) % 60;
        const int centiseconds = static_cast<int>(seconds * 100.f) % 100;

        std::ostringstream result;
        result << std::setfill('0') << std::setw(2) << minutes
               << ':' << std::setw(2) << wholeSeconds
               << '.' << std::setw(2) << centiseconds;
        return result.str();
    }

    std::string formatStageNumber(std::size_t index)
    {
        const std::size_t num = index + 1;
        return num < 10 ? ("0" + std::to_string(num)) : std::to_string(num);
    }
}

LevelSelectState::LevelSelectState(AssetManager& assets, std::queue<StateRequest>& stateRequests)
    : State(assets, stateRequests),
      backdrop(true, false),
      totalStarsText(UITheme::makeText(assets, "0 / 0", 20, UITheme::gold)),
      totalStarIcon(assets.getTexture("assets/images/star_filled.png"))
{
    panel = UITheme::makePanel({24.f, 20.f}, {1232.f, 680.f});

    sf::Text headerTitle = UITheme::makeText(assets, "SELECT LEVEL", 34, UITheme::text);
    UITheme::centerText(headerTitle, {640.f, 67.f});
    texts.push_back(std::move(headerTitle));

    Button backButton(
        sf::RectangleShape(),
        UITheme::secondaryButtonHover,
        UITheme::secondaryButton,
        sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "MAIN MENU", 18),
        assets
    );
    backButton.setPosition({166.f, 67.f});
    backButton.setSize({168.f, 44.f});
    backButton.setSecondaryStyle();
    navigationButtons.push_back(backButton);

    totalStarIcon.setOrigin({32.f, 32.f});
    totalStarIcon.setPosition({1056.f, 67.f});
    totalStarIcon.setScale({0.42f, 0.42f});

    const auto levelFiles = getLevelFiles();
    maxTotalStars = static_cast<int>(levelFiles.size()) * 3;

    const bool compactGrid = levelFiles.size() > 9;
    const std::size_t cols = compactGrid ? 4 : 3;
    const float cardW = compactGrid ? 228.f : 272.f;
    const float cardH = compactGrid ? 116.f : 138.f;
    const float gapX = compactGrid ? 24.f : 36.f;
    const float gapY = compactGrid ? 18.f : 24.f;

    const float totalGridW = static_cast<float>(cols) * cardW + static_cast<float>(cols - 1) * gapX;
    const float startX = (Display::virtualResolution.x - totalGridW) * 0.5f;
    const float startY = compactGrid ? 136.f : 150.f;

    const sf::Texture& filledTexture = assets.getTexture("assets/images/star_filled.png");
    const sf::Texture& emptyTexture = assets.getTexture("assets/images/star_empty.png");

    for (std::size_t index = 0; index < levelFiles.size(); ++index)
    {
        const std::size_t col = index % cols;
        const std::size_t row = index / cols;
        const float left = startX + static_cast<float>(col) * (cardW + gapX);
        const float top = startY + static_cast<float>(row) * (cardH + gapY);
        const sf::Vector2f center{left + cardW * 0.5f, top + cardH * 0.5f};

        cardBounds.push_back({{left, top}, {cardW, cardH}});

        Button levelButton(
            sf::RectangleShape(),
            UITheme::secondaryButtonHover,
            UITheme::secondaryButton,
            sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "", 16),
            assets
        );
        levelButton.setPosition(center);
        levelButton.setSize({cardW, cardH});
        levelButton.setSecondaryStyle();
        if (LevelProgress::getStars(static_cast<int>(index)) == 3)
            levelButton.setBorderColor(UITheme::gold);
        buttons.push_back(levelButton);

        sf::Text tag = UITheme::makeText(
            assets,
            "STAGE " + formatStageNumber(index),
            13,
            UITheme::accent
        );
        tag.setPosition({left + 16.f, top + 12.f});
        stageTags.push_back(std::move(tag));

        sf::Text best = UITheme::makeText(
            assets,
            formatBestTime(LevelProgress::getBestTime(static_cast<int>(index))),
            13,
            UITheme::mutedText
        );
        const sf::FloatRect bestBounds = best.getLocalBounds();
        best.setOrigin({bestBounds.position.x + bestBounds.size.x, bestBounds.position.y});
        best.setPosition({left + cardW - 16.f, top + 14.f});
        bestTimes.push_back(std::move(best));

        sf::Text number = UITheme::makeText(
            assets,
            formatStageNumber(index),
            compactGrid ? 34u : 40u,
            UITheme::text
        );
        UITheme::centerText(number, {center.x, top + cardH * 0.44f});
        stageNumbers.push_back(std::move(number));

        std::array<sf::Sprite, 3> filledRow = {
            sf::Sprite(filledTexture),
            sf::Sprite(filledTexture),
            sf::Sprite(filledTexture)
        };
        std::array<sf::Sprite, 3> emptyRow = {
            sf::Sprite(emptyTexture),
            sf::Sprite(emptyTexture),
            sf::Sprite(emptyTexture)
        };
        for (std::size_t star = 0; star < 3; ++star)
        {
            const sf::Vector2f starPos{
                center.x + 32.f * (static_cast<float>(star) - 1.f),
                top + cardH - 28.f
            };
            filledRow[star].setOrigin({32.f, 32.f});
            emptyRow[star].setOrigin({32.f, 32.f});
            filledRow[star].setPosition(starPos);
            emptyRow[star].setPosition(starPos);
            filledRow[star].setScale({0.42f, 0.42f});
            emptyRow[star].setScale({0.42f, 0.42f});
        }
        filledStars.push_back(std::move(filledRow));
        emptyStars.push_back(std::move(emptyRow));
    }
}

void LevelSelectState::processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window)
{
    if (!event.has_value())
        return;

    if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>())
    {
        if (mousePressed->button != sf::Mouse::Button::Left)
            return;

        const sf::Vector2f mousePosition = Display::mousePosition(window);
        for (std::size_t index = 0; index < buttons.size(); ++index)
        {
            if (buttons[index].isHovered(mousePosition))
            {
                stateRequests.push(
                    StateRequest(StateRequest::Type::Pop, StateID::Null, static_cast<int>(index))
                );
                stateRequests.push(
                    StateRequest(StateRequest::Type::Push, StateID::Level, static_cast<int>(index))
                );
                return;
            }
        }
        if (navigationButtons[0].isHovered(mousePosition))
        {
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Push, StateID::Menu));
        }
    }
    else if (const auto* keyPressed = event->getIf<sf::Event::KeyPressed>())
    {
        if (keyPressed->scancode == sf::Keyboard::Scan::Escape)
        {
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Push, StateID::Menu));
        }
    }
}

void LevelSelectState::update(float dt, sf::RenderWindow& window)
{
    backdrop.update(dt);
    const sf::Vector2f mousePosition = Display::mousePosition(window);
    for (auto& button : buttons)
        button.update(mousePosition);
    for (auto& button : navigationButtons)
        button.update(mousePosition);
}

void LevelSelectState::render(sf::RenderWindow& window)
{
    const sf::View previousView = window.getView();
    sf::View menuView = window.getView();
    window.setView(menuView);

    backdrop.render(window, Display::virtualResolution);

    // Top header panel
    UIStyle::drawPanel(window, {{60.f, 28.f}, {1160.f, 78.f}});
    for (auto& button : navigationButtons)
        button.render(window);
    for (auto& text : texts)
        UIStyle::drawTextWithShadow(window, text);

    int totalStars = 0;
    for (std::size_t index = 0; index < buttons.size(); ++index)
        totalStars += LevelProgress::getStars(static_cast<int>(index));

    UIStyle::drawBadge(
        window,
        {{1022.f, 44.f}, {168.f, 46.f}},
        sf::Color(18, 36, 64, 235),
        sf::Color(11, 22, 42, 240),
        sf::Color(255, 212, 82, 165)
    );
    window.draw(totalStarIcon);
    totalStarsText.setString(std::to_string(totalStars) + " / " + std::to_string(maxTotalStars));
    UITheme::centerText(totalStarsText, {1126.f, 66.f});
    UIStyle::drawTextWithShadow(window, totalStarsText);

    // Stage cards
    for (std::size_t index = 0; index < buttons.size(); ++index)
    {
        buttons[index].render(window);

        const float lift = buttons[index].isHovered() ? -2.f : 0.f;
        const sf::Vector2f offset{0.f, lift};

        sf::Text tag = stageTags[index];
        tag.setPosition(tag.getPosition() + offset);
        UIStyle::drawTextWithShadow(window, tag);

        sf::Text best = bestTimes[index];
        best.setPosition(best.getPosition() + offset);
        UIStyle::drawTextWithShadow(window, best);

        sf::Text number = stageNumbers[index];
        number.setPosition(number.getPosition() + offset);
        if (buttons[index].isHovered())
            number.setFillColor(UITheme::accentHover);
        UIStyle::drawTextWithShadow(window, number);

        const int stars = LevelProgress::getStars(static_cast<int>(index));
        for (int star = 0; star < 3; ++star)
        {
            sf::Sprite s = (star < stars) ? filledStars[index][star] : emptyStars[index][star];
            s.setPosition(s.getPosition() + offset);
            window.draw(s);
        }
    }

    window.setView(previousView);
}
