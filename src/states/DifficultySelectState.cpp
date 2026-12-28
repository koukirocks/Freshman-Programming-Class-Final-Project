#include "states/DifficultySelectState.hpp"

#include "LevelProgress.hpp"
#include "UIStyle.hpp"
#include "UITheme.hpp"

#include <SFML/Graphics.hpp>

#include <array>
#include <string>

namespace
{
    constexpr std::array<GameSettings::Difficulty, 4> cardDifficulties = {
        GameSettings::Difficulty::Easy,
        GameSettings::Difficulty::Normal,
        GameSettings::Difficulty::Hard,
        GameSettings::Difficulty::Extreme
    };

    const sf::Color easyColor(88, 218, 180);
    const sf::Color normalColor = UITheme::accent;
    const sf::Color hardColor = UITheme::gold;
    const sf::Color extremeColor = UITheme::coral;

    sf::Color difficultyAccent(std::size_t idx)
    {
        switch (idx)
        {
            case 0: return easyColor;
            case 1: return normalColor;
            case 2: return hardColor;
            case 3: return extremeColor;
        }
        return normalColor;
    }

    sf::Text makeUtf8Text(
        AssetManager& assets,
        const std::string& utf8,
        unsigned int size,
        sf::Color color = UITheme::text
    )
    {
        sf::Text result(
            assets.getFont("assets/fonts/NotoSansSC.ttf"),
            sf::String::fromUtf8(utf8.begin(), utf8.end()),
            size
        );
        result.setFillColor(color);
        result.setStyle(sf::Text::Bold);
        return result;
    }

    sf::Text makeCardBody(AssetManager& assets, const std::string& text)
    {
        sf::Text result = makeUtf8Text(assets, text, 21, UITheme::text);
        result.setLineSpacing(1.35f);
        return result;
    }
}

DifficultySelectState::DifficultySelectState(
    AssetManager& assets,
    std::queue<StateRequest>& stateRequests
)
    : State(assets, stateRequests),
      backdrop(true, false),
      titleText(makeUtf8Text(assets, "選擇難度與輔助", 51, UITheme::text)),
      subtitleText(makeUtf8Text(
          assets,
          "以下僅調整畫面輔助資訊的顯示方式，不會改變關卡內容，隨時都能在「設定」中更改。",
          24,
          UITheme::mutedText
      )),
      escHintText(makeUtf8Text(assets, "ESC  返回", 21, UITheme::mutedText)),
      reminderTitleText(makeUtf8Text(assets, "開始前的提醒", 60, UITheme::accent)),
      reminderHeadlineText(makeUtf8Text(assets, "請務必仔細閱讀所有關卡說明！", 57, UITheme::gold)),
      reminderBodyText(makeUtf8Text(
          assets,
          "本遊戲的 3D 切面視角、旋轉規則與各種機關\n都有不少關鍵細節，每一關的說明會幫助你了解\n遊戲如何運作，也能避免錯過重要操作提示。",
          45,
          UITheme::text
      )),
      reminderContinueButton(
          sf::RectangleShape(),
          UITheme::accentHover,
          UITheme::accent,
          makeUtf8Text(assets, "繼續選擇難度", 30, UITheme::buttonText),
          assets
      ),
      selectedDifficulty(GameSettings::difficulty),
      cardTags{
          makeUtf8Text(assets, "完整輔助", 20, easyColor),
          makeUtf8Text(assets, "推薦設定", 20, normalColor),
          makeUtf8Text(assets, "精簡介面", 20, hardColor),
          makeUtf8Text(assets, "純淨視角", 20, extremeColor)
      },
      cardTitles{
          makeUtf8Text(assets, "簡單", 42, UITheme::text),
          makeUtf8Text(assets, "普通", 42, UITheme::text),
          makeUtf8Text(assets, "困難", 42, UITheme::text),
          makeUtf8Text(assets, "極限", 42, UITheme::text)
      },
      cardBodies{
          makeCardBody(
              assets,
              "顯示完整小地圖（含地形、\n岩漿與終點位置），\n並開啟角度指針與旋轉提示。\n\n適合想先熟悉 3D 切面\n與操作節奏的遊玩方式。"
          ),
          makeCardBody(
              assets,
              "顯示基礎地形小地圖\n（岩漿與終點不特別標色），\n並保留角度指針與旋轉提示。\n\n兼顧方向參考與探索感，\n適合多數玩家作為起點。"
          ),
          makeCardBody(
              assets,
              "關閉小地圖與旋轉提示，\n僅保留左上角的角度指針。\n\n適合想靠自己的觀察與\n空間感尋找路線的玩家。\n(Ps. 十分難，不適合新玩家\n適合喜歡坐牢的玩家)"
          ),
          makeCardBody(
              assets,
              "關閉小地圖、角度指針\n與所有旋轉提示輔助。\n\n只保留純粹的遊戲畫面，\n完全依賴空間記憶與直覺。\n(Ps. 地獄體驗)"
          )
      },
      cardFooters{
          makeUtf8Text(assets, "", 20, easyColor),
          makeUtf8Text(assets, "", 20, normalColor),
          makeUtf8Text(assets, "", 20, hardColor),
          makeUtf8Text(assets, "", 20, extremeColor)
      },
      backButton(
          sf::RectangleShape(),
          UITheme::secondaryButtonHover,
          UITheme::secondaryButton,
          makeUtf8Text(assets, "返回", 28, UITheme::text),
          assets
      ),
      startButton(
          sf::RectangleShape(),
          UITheme::accentHover,
          UITheme::accent,
          makeUtf8Text(assets, "開始第一關", 30, UITheme::buttonText),
          assets
      )
{
    UITheme::centerText(titleText, {960.f, 132.f});
    UITheme::centerText(subtitleText, {960.f, 195.f});
    UITheme::centerText(escHintText, {1632.f, 123.f});

    UITheme::centerText(reminderTitleText, {960.f, 201.f});
    UITheme::centerText(reminderHeadlineText, {960.f, 369.f});
    reminderBodyText.setLineSpacing(1.45f);
    UITheme::centerText(reminderBodyText, {960.f, 573.f});

    reminderContinueButton.setPosition({1080.f, 873.f});
    reminderContinueButton.setSize({420.f, 81.f});
    reminderContinueButton.setTextColor(UITheme::buttonText);

    backButton.setPosition({660.f, 873.f});
    backButton.setSize({285.f, 75.f});
    backButton.setSecondaryStyle();

    startButton.setPosition({1125.f, 924.f});
    startButton.setSize({405.f, 81.f});
    startButton.setTextColor(UITheme::buttonText);

    rebuildCards();
    assets.playMusic("assets/sounds/bgm_menu.wav", 52.f, 1.f);
}

void DifficultySelectState::rebuildCards()
{
    cardButtons.clear();

    const float centersX[4] = {375.f, 765.f, 1155.f, 1545.f};
    constexpr float cardW = 363.f;
    constexpr float cardH = 510.f;
    constexpr float cardCenterY = 552.f;
    const float cardTop = cardCenterY - cardH * 0.5f;

    for (std::size_t i = 0; i < 4; ++i)
    {
        const bool selected = (selectedDifficulty == cardDifficulties[i]);
        const sf::Color accent = difficultyAccent(i);

        Button card(
            sf::RectangleShape(),
            selected ? sf::Color(28, 58, 96) : UITheme::secondaryButtonHover,
            selected ? sf::Color(22, 48, 82) : UITheme::secondaryButton,
            sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "", 24),
            assets
        );
        card.setPosition({centersX[i], cardCenterY});
        card.setSize({cardW, cardH});
        card.setBorderColor(selected ? accent : sf::Color(58, 92, 136));
        cardButtons.push_back(card);

        const float left = centersX[i] - cardW * 0.5f;
        UITheme::centerText(cardTags[i], {centersX[i], cardTop + 39.f});
        UITheme::centerText(cardTitles[i], {centersX[i], cardTop + 90.f});
        cardTitles[i].setFillColor(selected ? accent : UITheme::text);

        cardBodies[i].setPosition({left + 30.f, cardTop + 168.f});

        const std::string footerText = selected ? "已選擇" : "點擊選擇";
        cardFooters[i].setString(sf::String::fromUtf8(footerText.begin(), footerText.end()));
        cardFooters[i].setFillColor(selected ? accent : UITheme::mutedText);
        UITheme::centerText(cardFooters[i], {centersX[i], cardTop + cardH - 39.f});
    }
}

void DifficultySelectState::processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window)
{
    if (!event.has_value())
        return;

    if (currentPage == Page::Reminder)
    {
        if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>())
        {
            if (mousePressed->button != sf::Mouse::Button::Left)
                return;

            const sf::Vector2f mousePosition = Display::mousePosition(window);
            if (backButton.isHovered(mousePosition))
            {
                assets.playSound("assets/sounds/ui_back.wav", 82.f);
                stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
                stateRequests.push(StateRequest(StateRequest::Type::Push, StateID::LevelSelect));
            }
            else if (reminderContinueButton.isHovered(mousePosition))
            {
                assets.playSound("assets/sounds/ui_click.wav", 85.f);
                currentPage = Page::Difficulty;
                backButton.setPosition({720.f, 924.f});
                backButton.syncHover(mousePosition);
                startButton.syncHover(mousePosition);
                for (auto& card : cardButtons)
                    card.syncHover(mousePosition);
            }
        }
        else if (const auto* keyPressed = event->getIf<sf::Event::KeyPressed>())
        {
            if (keyPressed->scancode == sf::Keyboard::Scan::Escape)
            {
                assets.playSound("assets/sounds/ui_back.wav", 82.f);
                stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
                stateRequests.push(StateRequest(StateRequest::Type::Push, StateID::LevelSelect));
            }
            else if (keyPressed->scancode == sf::Keyboard::Scan::Enter
                || keyPressed->scancode == sf::Keyboard::Scan::Space)
            {
                assets.playSound("assets/sounds/ui_click.wav", 85.f);
                currentPage = Page::Difficulty;
                backButton.setPosition({720.f, 924.f});
                const sf::Vector2f mousePosition = Display::mousePosition(window);
                backButton.syncHover(mousePosition);
                startButton.syncHover(mousePosition);
                for (auto& card : cardButtons)
                    card.syncHover(mousePosition);
            }
        }
        return;
    }

    if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>())
    {
        if (mousePressed->button != sf::Mouse::Button::Left)
            return;

        const sf::Vector2f mousePosition = Display::mousePosition(window);
        for (std::size_t i = 0; i < cardButtons.size(); ++i)
        {
            if (cardButtons[i].isHovered(mousePosition))
            {
                assets.playSound("assets/sounds/ui_click.wav", 85.f);
                selectedDifficulty = cardDifficulties[i];
                rebuildCards();
                for (auto& card : cardButtons)
                    card.syncHover(mousePosition);
                return;
            }
        }

        if (backButton.isHovered(mousePosition))
        {
            assets.playSound("assets/sounds/ui_back.wav", 82.f);
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Push, StateID::LevelSelect));
        }
        else if (startButton.isHovered(mousePosition))
        {
            assets.playSound("assets/sounds/ui_click.wav", 85.f);
            GameSettings::applyDifficulty(selectedDifficulty);
            GameSettings::difficultyChosen = true;
            LevelProgress::resetCurrentLevelDeaths();
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Push, StateID::Level, 0));
        }
    }
    else if (const auto* keyPressed = event->getIf<sf::Event::KeyPressed>())
    {
        if (keyPressed->scancode == sf::Keyboard::Scan::Escape)
        {
            assets.playSound("assets/sounds/ui_back.wav", 82.f);
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Push, StateID::LevelSelect));
        }
        else if (keyPressed->scancode == sf::Keyboard::Scan::Enter
            || keyPressed->scancode == sf::Keyboard::Scan::Space)
        {
            assets.playSound("assets/sounds/ui_click.wav", 85.f);
            GameSettings::applyDifficulty(selectedDifficulty);
            GameSettings::difficultyChosen = true;
            LevelProgress::resetCurrentLevelDeaths();
            stateRequests.push(StateRequest(StateRequest::Type::Pop, StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Push, StateID::Level, 0));
        }
    }
}

void DifficultySelectState::update(float dt, sf::RenderWindow& window)
{
    assets.playMusic("assets/sounds/bgm_menu.wav", 52.f, 1.f);
    backdrop.update(dt);
    const sf::Vector2f mousePosition = Display::mousePosition(window);
    if (currentPage == Page::Reminder)
    {
        backButton.update(mousePosition);
        reminderContinueButton.update(mousePosition);
        return;
    }
    for (auto& card : cardButtons)
        card.update(mousePosition);
    backButton.update(mousePosition);
    startButton.update(mousePosition);
}

void DifficultySelectState::render(sf::RenderWindow& window)
{
    const sf::View previousView = window.getView();
    Display::setView(window, Display::virtualCenter);

    backdrop.render(window, Display::virtualResolution);

    if (currentPage == Page::Reminder)
    {
        UIStyle::drawPanel(window, {{180.f, 105.f}, {1560.f, 870.f}}, UITheme::gold);
        UIStyle::drawDivider(window, 960.f, 270.f, 1320.f, UITheme::gold);

        UIStyle::drawTextWithShadow(window, reminderTitleText);
        UIStyle::drawTextWithShadow(window, reminderHeadlineText);
        UIStyle::drawTextWithShadow(window, reminderBodyText);

        sf::Text escCopy = escHintText;
        UITheme::centerText(escCopy, {1590.f, 201.f});
        UIStyle::drawTextWithShadow(window, escCopy);

        UIStyle::drawDivider(window, 960.f, 774.f, 1320.f);
        backButton.render(window);
        reminderContinueButton.render(window);

        window.setView(previousView);
        return;
    }

    UIStyle::drawPanel(window, {{138.f, 66.f}, {1644.f, 948.f}});
    UIStyle::drawDivider(window, 960.f, 237.f, 1440.f);

    UIStyle::drawTextWithShadow(window, titleText);
    UIStyle::drawTextWithShadow(window, subtitleText);
    UIStyle::drawTextWithShadow(window, escHintText);

    const float centersX[4] = {375.f, 765.f, 1155.f, 1545.f};
    constexpr float cardH = 510.f;
    constexpr float cardTop = 552.f - cardH * 0.5f;

    for (std::size_t i = 0; i < 4; ++i)
    {
        cardButtons[i].render(window);
        const float lift = cardButtons[i].isHovered() ? -3.f : 0.f;
        const sf::Vector2f offset{0.f, lift};

        UIStyle::drawDivider(window, centersX[i], cardTop + 132.f + lift, 285.f, difficultyAccent(i));

        sf::Text tag = cardTags[i];
        tag.setPosition(tag.getPosition() + offset);
        UIStyle::drawTextWithShadow(window, tag);

        sf::Text title = cardTitles[i];
        title.setPosition(title.getPosition() + offset);
        UIStyle::drawTextWithShadow(window, title);

        sf::Text body = cardBodies[i];
        body.setPosition(body.getPosition() + offset);
        UIStyle::drawTextWithShadow(window, body);

        sf::Text footer = cardFooters[i];
        footer.setPosition(footer.getPosition() + offset);
        UIStyle::drawTextWithShadow(window, footer);
    }

    UIStyle::drawDivider(window, 960.f, 843.f, 1440.f);
    backButton.render(window);
    startButton.render(window);

    window.setView(previousView);
}
