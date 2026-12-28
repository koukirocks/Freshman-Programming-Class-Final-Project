#include "states/DifficultySelectState.hpp"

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

    sf::Text makeCardBody(AssetManager& assets, const std::string& text)
    {
        sf::Text result = UITheme::makeText(assets, text, 14, UITheme::text);
        result.setLineSpacing(1.25f);
        return result;
    }
}

DifficultySelectState::DifficultySelectState(
    AssetManager& assets,
    std::queue<StateRequest>& stateRequests
)
    : State(assets, stateRequests),
      backdrop(true, false),
      titleText(UITheme::makeText(assets, "CHOOSE DIFFICULTY", 34, UITheme::text)),
      subtitleText(UITheme::makeText(
          assets,
          "Pick how much guidance you want. You can change this anytime in Settings.",
          16,
          UITheme::mutedText
      )),
      escHintText(UITheme::makeText(assets, "ESC  BACK", 14, UITheme::mutedText)),
      selectedDifficulty(GameSettings::difficulty),
      cardTags{
          UITheme::makeText(assets, "RELAXED", 13, easyColor),
          UITheme::makeText(assets, "RECOMMENDED", 13, normalColor),
          UITheme::makeText(assets, "CHALLENGE", 13, hardColor),
          UITheme::makeText(assets, "PURE", 13, extremeColor)
      },
      cardTitles{
          UITheme::makeText(assets, "EASY", 28, UITheme::text),
          UITheme::makeText(assets, "NORMAL", 28, UITheme::text),
          UITheme::makeText(assets, "HARD", 28, UITheme::text),
          UITheme::makeText(assets, "EXTREME", 28, UITheme::text)
      },
      cardBodies{
          makeCardBody(
              assets,
              "Extra visual guidance to\nhelp you keep your bearings.\n\n"
              "Best for a smoother, less\npunishing first playthrough."
          ),
          makeCardBody(
              assets,
              "Balanced spatial help\nwithout spoiling surprises.\n\n"
              "Enough to stay oriented\nwhile figuring out the path."
          ),
          makeCardBody(
              assets,
              "Minimal guidance.\n\n"
              "Relies on your own sense\nof space and direction\nas you explore."
          ),
          makeCardBody(
              assets,
              "No visual aids at all.\n\n"
              "Zero HUD helpers--just\nobservation, memory,\nand instinct."
          )
      },
      cardFooters{
          UITheme::makeText(assets, "", 13, easyColor),
          UITheme::makeText(assets, "", 13, normalColor),
          UITheme::makeText(assets, "", 13, hardColor),
          UITheme::makeText(assets, "", 13, extremeColor)
      },
      backButton(
          sf::RectangleShape(),
          UITheme::secondaryButtonHover,
          UITheme::secondaryButton,
          sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "BACK", 19),
          assets
      ),
      startButton(
          sf::RectangleShape(),
          UITheme::accentHover,
          UITheme::accent,
          sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "START LEVEL 1", 20),
          assets
      )
{
    UITheme::centerText(titleText, {640.f, 88.f});
    UITheme::centerText(subtitleText, {640.f, 130.f});
    UITheme::centerText(escHintText, {1088.f, 82.f});

    backButton.setPosition({480.f, 616.f});
    backButton.setSize({190.f, 50.f});
    backButton.setSecondaryStyle();

    startButton.setPosition({750.f, 616.f});
    startButton.setSize({270.f, 54.f});
    startButton.setTextColor(UITheme::buttonText);

    rebuildCards();
    assets.playMusic("assets/sounds/bgm_menu.wav", 52.f, 1.f);
}

void DifficultySelectState::rebuildCards()
{
    cardButtons.clear();

    const float centersX[4] = {250.f, 510.f, 770.f, 1030.f};
    constexpr float cardW = 242.f;
    constexpr float cardH = 340.f;
    constexpr float cardCenterY = 368.f;
    const float cardTop = cardCenterY - cardH * 0.5f;

    for (std::size_t i = 0; i < 4; ++i)
    {
        const bool selected = (selectedDifficulty == cardDifficulties[i]);
        const sf::Color accent = difficultyAccent(i);

        Button card(
            sf::RectangleShape(),
            selected ? sf::Color(28, 58, 96) : UITheme::secondaryButtonHover,
            selected ? sf::Color(22, 48, 82) : UITheme::secondaryButton,
            sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "", 16),
            assets
        );
        card.setPosition({centersX[i], cardCenterY});
        card.setSize({cardW, cardH});
        card.setBorderColor(selected ? accent : sf::Color(58, 92, 136));
        cardButtons.push_back(card);

        const float left = centersX[i] - cardW * 0.5f;
        UITheme::centerText(cardTags[i], {centersX[i], cardTop + 26.f});
        UITheme::centerText(cardTitles[i], {centersX[i], cardTop + 60.f});
        cardTitles[i].setFillColor(selected ? accent : UITheme::text);

        cardBodies[i].setPosition({left + 20.f, cardTop + 112.f});

        cardFooters[i].setString(selected ? "SELECTED" : "CLICK TO SELECT");
        cardFooters[i].setFillColor(selected ? accent : UITheme::mutedText);
        UITheme::centerText(cardFooters[i], {centersX[i], cardTop + cardH - 26.f});
    }
}

void DifficultySelectState::processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window)
{
    if (!event.has_value())
        return;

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
    UIStyle::drawPanel(window, {{92.f, 44.f}, {1096.f, 632.f}});
    UIStyle::drawDivider(window, 640.f, 158.f, 960.f);

    UIStyle::drawTextWithShadow(window, titleText);
    UIStyle::drawTextWithShadow(window, subtitleText);
    UIStyle::drawTextWithShadow(window, escHintText);

    const float centersX[4] = {250.f, 510.f, 770.f, 1030.f};
    constexpr float cardH = 340.f;
    constexpr float cardTop = 368.f - cardH * 0.5f;

    for (std::size_t i = 0; i < 4; ++i)
    {
        cardButtons[i].render(window);
        const float lift = cardButtons[i].isHovered() ? -2.f : 0.f;
        const sf::Vector2f offset{0.f, lift};

        UIStyle::drawDivider(window, centersX[i], cardTop + 88.f + lift, 190.f, difficultyAccent(i));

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

    UIStyle::drawDivider(window, 640.f, 562.f, 960.f);
    backButton.render(window);
    startButton.render(window);

    window.setView(previousView);
}
