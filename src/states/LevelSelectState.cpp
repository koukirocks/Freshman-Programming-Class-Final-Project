#include "states/LevelSelectState.hpp"

#include "AssetManager.hpp"
#include "GameSettings.hpp"
#include "LevelProgress.hpp"
#include "UIStyle.hpp"
#include "UITheme.hpp"
#include "game/Level.hpp"
#include "objects/Button.hpp"

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>

namespace
{
    constexpr float scrollViewportTop = 128.f;
    constexpr float scrollViewportBottom = 696.f;
    constexpr float scrollViewportHeight = scrollViewportBottom - scrollViewportTop;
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

    std::string levelTypeLabel(LevelType type)
    {
        switch (type)
        {
            case LevelType::Tutorial:
                return "TUTORIAL";
            case LevelType::Normal:
                return "NORMAL";
            case LevelType::Hard:
                return "HARD";
        }
        return "NORMAL";
    }

    sf::Color levelTypeColor(LevelType type, bool unlocked)
    {
        if (!unlocked)
            return sf::Color(92, 114, 148);

        switch (type)
        {
            case LevelType::Tutorial:
                return UITheme::gold;
            case LevelType::Normal:
                return UITheme::accent;
            case LevelType::Hard:
                return UITheme::coral;
        }
        return UITheme::accent;
    }

    void drawPadlockIcon(sf::RenderTarget& target, sf::Vector2f center, sf::Color color)
    {
        sf::VertexArray verts(sf::PrimitiveType::Triangles);
        const auto addRect = [&](float x, float y, float w, float h, sf::Color c)
        {
            verts.append(sf::Vertex{{x, y}, c, {}});
            verts.append(sf::Vertex{{x + w, y}, c, {}});
            verts.append(sf::Vertex{{x + w, y + h}, c, {}});
            verts.append(sf::Vertex{{x, y}, c, {}});
            verts.append(sf::Vertex{{x + w, y + h}, c, {}});
            verts.append(sf::Vertex{{x, y + h}, c, {}});
        };

        // Shackle
        addRect(center.x - 4.f, center.y - 8.f, 8.f, 2.f, color);
        addRect(center.x - 4.f, center.y - 6.f, 2.f, 4.f, color);
        addRect(center.x + 2.f, center.y - 6.f, 2.f, 4.f, color);

        // Lock body
        addRect(center.x - 6.f, center.y - 2.f, 12.f, 9.f, color);

        // Keyhole cutout
        const sf::Color cutout(13, 24, 42);
        addRect(center.x - 1.f, center.y + 1.f, 2.f, 3.5f, cutout);

        target.draw(verts);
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
    levelTypes = getLevelTypes(levelFiles);
    unlockedLevels = LevelProgress::getUnlockedLevels(levelTypes);
    maxTotalStars = static_cast<int>(levelFiles.size()) * 3;

    constexpr std::size_t cols = 3;
    constexpr float cardW = 272.f;
    constexpr float cardH = 138.f;
    constexpr float gapX = 36.f;
    constexpr float gapY = 24.f;
    constexpr float topPadding = 22.f;
    constexpr float bottomPadding = 28.f;

    const float totalGridW = static_cast<float>(cols) * cardW + static_cast<float>(cols - 1) * gapX;
    const float startX = (Display::virtualResolution.x - totalGridW) * 0.5f;
    const float startY = scrollViewportTop + topPadding;

    const std::size_t rows = (levelFiles.size() + cols - 1) / cols;
    totalContentHeight = rows == 0
        ? 0.f
        : topPadding
            + static_cast<float>(rows) * cardH
            + static_cast<float>(rows - 1) * gapY
            + bottomPadding;
    maxScrollOffset = std::max(0.f, totalContentHeight - scrollViewportHeight);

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

        const bool unlocked = unlockedLevels[index];
        const LevelType levelType = levelTypes[index];

        Button levelButton(
            sf::RectangleShape(),
            UITheme::secondaryButtonHover,
            UITheme::secondaryButton,
            sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "", 16),
            assets
        );
        levelButton.setPosition(center);
        levelButton.setSize({cardW, cardH});
        if (unlocked)
        {
            levelButton.setSecondaryStyle();
            if (LevelProgress::getStars(static_cast<int>(index)) == 3)
                levelButton.setBorderColor(UITheme::gold);
        }
        else
        {
            levelButton.setLockedStyle();
        }
        buttons.push_back(levelButton);

        sf::Text tag = UITheme::makeText(
            assets,
            levelTypeLabel(levelType),
            13,
            levelTypeColor(levelType, unlocked)
        );
        tag.setPosition({left + 16.f, top + 12.f});
        stageTags.push_back(std::move(tag));

        sf::Text best = UITheme::makeText(
            assets,
            formatBestTime(LevelProgress::getBestTime(static_cast<int>(index))),
            13,
            unlocked ? UITheme::mutedText : sf::Color(78, 96, 126)
        );
        const sf::FloatRect bestBounds = best.getLocalBounds();
        best.setOrigin({bestBounds.position.x + bestBounds.size.x, bestBounds.position.y});
        best.setPosition({left + cardW - 16.f, top + 14.f});
        bestTimes.push_back(std::move(best));

        sf::Text number = UITheme::makeText(
            assets,
            formatStageNumber(index),
            40u,
            unlocked ? UITheme::text : sf::Color(92, 114, 148)
        );
        UITheme::centerText(number, {center.x, top + cardH * 0.44f});
        stageNumbers.push_back(std::move(number));

        sf::Text lockedLabel = UITheme::makeText(
            assets,
            "LOCKED",
            13,
            sf::Color(116, 140, 174)
        );
        UITheme::centerText(lockedLabel, {center.x + 11.f, top + cardH - 28.f});
        lockedLabels.push_back(std::move(lockedLabel));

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

    assets.playMusic("assets/sounds/bgm_menu.wav", 52.f, 1.f);
}

sf::FloatRect LevelSelectState::getScrollbarTrackBounds() const
{
    return {{1208.f, scrollViewportTop + 14.f}, {10.f, scrollViewportHeight - 28.f}};
}

sf::FloatRect LevelSelectState::getScrollbarThumbBounds() const
{
    const sf::FloatRect track = getScrollbarTrackBounds();
    if (maxScrollOffset <= 0.f || totalContentHeight <= 0.f)
        return track;

    const float visibleRatio = std::clamp(scrollViewportHeight / totalContentHeight, 0.f, 1.f);
    const float thumbH = std::max(44.f, track.size.y * visibleRatio);
    const float travel = std::max(0.f, track.size.y - thumbH);
    const float fraction = std::clamp(scrollOffset / maxScrollOffset, 0.f, 1.f);
    return {{track.position.x, track.position.y + travel * fraction}, {track.size.x, thumbH}};
}

void LevelSelectState::setScrollFromThumbTop(float thumbTop)
{
    if (maxScrollOffset <= 0.f)
        return;

    const sf::FloatRect track = getScrollbarTrackBounds();
    const sf::FloatRect thumb = getScrollbarThumbBounds();
    const float travel = std::max(1.f, track.size.y - thumb.size.y);
    const float fraction = std::clamp((thumbTop - track.position.y) / travel, 0.f, 1.f);
    targetScrollOffset = fraction * maxScrollOffset;
    scrollOffset = targetScrollOffset;
}

void LevelSelectState::processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window)
{
    if (!event.has_value())
        return;

    if (const auto* wheel = event->getIf<sf::Event::MouseWheelScrolled>())
    {
        if (wheel->wheel == sf::Mouse::Wheel::Vertical && maxScrollOffset > 0.f)
        {
            targetScrollOffset = std::clamp(
                targetScrollOffset - wheel->delta * 76.f,
                0.f,
                maxScrollOffset
            );
        }
    }
    else if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>())
    {
        if (mousePressed->button != sf::Mouse::Button::Left)
            return;

        const sf::Vector2f mousePosition = Display::mousePosition(window);
        if (navigationButtons[0].isHovered(mousePosition))
        {
            assets.playSound("assets/sounds/ui_back.wav", 82.f);
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Push, StateID::Menu));
            return;
        }

        if (maxScrollOffset > 0.f)
        {
            const sf::FloatRect track = getScrollbarTrackBounds();
            const sf::FloatRect thumb = getScrollbarThumbBounds();
            const sf::FloatRect trackHit{
                {track.position.x - 6.f, track.position.y},
                {track.size.x + 12.f, track.size.y}
            };
            if (trackHit.contains(mousePosition))
            {
                draggingScrollbar = true;
                if (mousePosition.y >= thumb.position.y
                    && mousePosition.y <= thumb.position.y + thumb.size.y)
                {
                    scrollbarDragGrabOffset = mousePosition.y - thumb.position.y;
                }
                else
                {
                    scrollbarDragGrabOffset = thumb.size.y * 0.5f;
                    setScrollFromThumbTop(mousePosition.y - scrollbarDragGrabOffset);
                }
                return;
            }
        }

        if (mousePosition.y >= scrollViewportTop && mousePosition.y <= scrollViewportBottom)
        {
            const sf::Vector2f scrolledMouse{mousePosition.x, mousePosition.y + scrollOffset};
            for (std::size_t index = 0; index < buttons.size(); ++index)
            {
                if (unlockedLevels[index] && buttons[index].isHovered(scrolledMouse))
                {
                    assets.playSound("assets/sounds/ui_click.wav", 85.f);
                    stateRequests.push(
                        StateRequest(StateRequest::Type::Pop, StateID::Null, static_cast<int>(index))
                    );
                    if (index == 0 && !GameSettings::difficultyChosen)
                    {
                        stateRequests.push(
                            StateRequest(StateRequest::Type::Push, StateID::DifficultySelect, static_cast<int>(index))
                        );
                    }
                    else
                    {
                        stateRequests.push(
                            StateRequest(StateRequest::Type::Push, StateID::Level, static_cast<int>(index))
                        );
                    }
                    return;
                }
            }
        }
    }
    else if (const auto* mouseMoved = event->getIf<sf::Event::MouseMoved>())
    {
        (void)mouseMoved;
        if (draggingScrollbar)
        {
            const sf::Vector2f mousePosition = Display::mousePosition(window);
            setScrollFromThumbTop(mousePosition.y - scrollbarDragGrabOffset);
        }
    }
    else if (const auto* mouseReleased = event->getIf<sf::Event::MouseButtonReleased>())
    {
        if (mouseReleased->button == sf::Mouse::Button::Left)
            draggingScrollbar = false;
    }
    else if (const auto* keyPressed = event->getIf<sf::Event::KeyPressed>())
    {
        if (keyPressed->scancode == sf::Keyboard::Scan::Escape)
        {
            assets.playSound("assets/sounds/ui_back.wav", 82.f);
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Push, StateID::Menu));
        }
        else if (maxScrollOffset > 0.f)
        {
            constexpr float rowStep = 162.f;
            if (keyPressed->scancode == sf::Keyboard::Scan::Down
                || keyPressed->scancode == sf::Keyboard::Scan::S)
            {
                targetScrollOffset = std::clamp(targetScrollOffset + rowStep, 0.f, maxScrollOffset);
            }
            else if (keyPressed->scancode == sf::Keyboard::Scan::Up
                || keyPressed->scancode == sf::Keyboard::Scan::W)
            {
                targetScrollOffset = std::clamp(targetScrollOffset - rowStep, 0.f, maxScrollOffset);
            }
            else if (keyPressed->scancode == sf::Keyboard::Scan::PageDown)
            {
                targetScrollOffset = std::clamp(
                    targetScrollOffset + scrollViewportHeight * 0.8f,
                    0.f,
                    maxScrollOffset
                );
            }
            else if (keyPressed->scancode == sf::Keyboard::Scan::PageUp)
            {
                targetScrollOffset = std::clamp(
                    targetScrollOffset - scrollViewportHeight * 0.8f,
                    0.f,
                    maxScrollOffset
                );
            }
        }
    }
}

void LevelSelectState::update(float dt, sf::RenderWindow& window)
{
    assets.playMusic("assets/sounds/bgm_menu.wav", 52.f, 1.f);
    backdrop.update(dt);

    if (maxScrollOffset > 0.f)
    {
        const float blend = 1.f - std::exp(-16.f * std::max(dt, 0.f));
        scrollOffset += (targetScrollOffset - scrollOffset) * blend;
        if (std::abs(targetScrollOffset - scrollOffset) < 0.25f)
            scrollOffset = targetScrollOffset;
    }

    const sf::Vector2f mousePosition = Display::mousePosition(window);
    const bool insideViewport = !draggingScrollbar
        && mousePosition.y >= scrollViewportTop
        && mousePosition.y <= scrollViewportBottom;
    const sf::Vector2f cardMouse = insideViewport
        ? sf::Vector2f{mousePosition.x, mousePosition.y + scrollOffset}
        : sf::Vector2f{-10000.f, -10000.f};

    for (auto& button : buttons)
        button.update(cardMouse);
    for (auto& button : navigationButtons)
        button.update(mousePosition);
}

void LevelSelectState::render(sf::RenderWindow& window)
{
    const sf::View previousView = window.getView();
    sf::View menuView = Display::makeView(window.getSize(), Display::virtualCenter);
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

    // Clipped scrollable viewport for stage cards
    const sf::FloatRect baseViewport = menuView.getViewport();
    const float normTop = scrollViewportTop / Display::virtualResolution.y;
    const float normHeight = scrollViewportHeight / Display::virtualResolution.y;
    sf::View scrollView(
        sf::FloatRect(
            {0.f, scrollViewportTop + scrollOffset},
            {Display::virtualResolution.x, scrollViewportHeight}
        )
    );
    scrollView.setViewport({
        {baseViewport.position.x, baseViewport.position.y + baseViewport.size.y * normTop},
        {baseViewport.size.x, baseViewport.size.y * normHeight}
    });
    window.setView(scrollView);

    // Stage cards
    for (std::size_t index = 0; index < buttons.size(); ++index)
    {
        const float cardTop = cardBounds[index].position.y;
        const float cardBottom = cardTop + cardBounds[index].size.y;
        if (cardBottom < scrollViewportTop + scrollOffset - 8.f
            || cardTop > scrollViewportBottom + scrollOffset + 8.f)
        {
            continue;
        }

        buttons[index].render(window);

        const bool unlocked = unlockedLevels[index];
        const float lift = (unlocked && buttons[index].isHovered()) ? -2.f : 0.f;
        const sf::Vector2f offset{0.f, lift};

        sf::Text tag = stageTags[index];
        tag.setPosition(tag.getPosition() + offset);
        UIStyle::drawTextWithShadow(window, tag);

        sf::Text best = bestTimes[index];
        best.setPosition(best.getPosition() + offset);
        UIStyle::drawTextWithShadow(window, best);

        sf::Text number = stageNumbers[index];
        number.setPosition(number.getPosition() + offset);
        if (unlocked && buttons[index].isHovered())
            number.setFillColor(UITheme::accentHover);
        UIStyle::drawTextWithShadow(window, number);

        if (unlocked)
        {
            const int stars = LevelProgress::getStars(static_cast<int>(index));
            for (int star = 0; star < 3; ++star)
            {
                sf::Sprite s = (star < stars) ? filledStars[index][star] : emptyStars[index][star];
                s.setPosition(s.getPosition() + offset);
                window.draw(s);
            }
        }
        else
        {
            const float centerX = cardBounds[index].position.x + cardBounds[index].size.x * 0.5f;
            const float lockY = cardBounds[index].position.y + cardBounds[index].size.y - 28.f;
            drawPadlockIcon(window, {centerX - 30.f, lockY}, sf::Color(116, 140, 174));
            UIStyle::drawTextWithShadow(window, lockedLabels[index]);
        }
    }

    // Scrollbar and top/bottom scroll fade hints
    window.setView(menuView);
    if (maxScrollOffset > 0.f)
    {
        const sf::FloatRect track = getScrollbarTrackBounds();
        const sf::FloatRect thumb = getScrollbarThumbBounds();

        sf::RectangleShape trackRect(track.size);
        trackRect.setPosition(track.position);
        trackRect.setFillColor(sf::Color(11, 22, 42, 210));
        trackRect.setOutlineColor(sf::Color(76, 201, 240, 80));
        trackRect.setOutlineThickness(1.f);
        window.draw(trackRect);

        const bool thumbActive = draggingScrollbar
            || thumb.contains(Display::mousePosition(window));
        sf::RectangleShape thumbRect(thumb.size);
        thumbRect.setPosition(thumb.position);
        thumbRect.setFillColor(thumbActive ? UITheme::accentHover : UITheme::accent);
        window.draw(thumbRect);
    }

    window.setView(previousView);
}
