#include "states/MenuState.hpp"

#include "AssetManager.hpp"
#include "Display.hpp"
#include "UIStyle.hpp"
#include "UITheme.hpp"
#include "objects/Button.hpp"

#include <SFML/Graphics.hpp>

#include <cmath>

namespace
{
    void drawSliceCubeEmblem(sf::RenderTarget& target, sf::Vector2f center, float time)
    {
        const float bob = std::sin(time * 2.2f) * 4.5f;
        const sf::Vector2f c{center.x, center.y + bob};

        sf::VertexArray cube(sf::PrimitiveType::Triangles);
        const float rx = 42.f;
        const float ry = 21.f;
        const float h = 42.f;

        const sf::Vector2f top{c.x, c.y - ry - h * 0.5f};
        const sf::Vector2f left{c.x - rx, c.y - h * 0.5f};
        const sf::Vector2f right{c.x + rx, c.y - h * 0.5f};
        const sf::Vector2f frontTop{c.x, c.y + ry - h * 0.5f};

        const sf::Vector2f leftBot{left.x, left.y + h};
        const sf::Vector2f rightBot{right.x, right.y + h};
        const sf::Vector2f frontBot{frontTop.x, frontTop.y + h};

        // Top face (icy frost)
        const sf::Color topCol(142, 226, 252, 235);
        cube.append(sf::Vertex{top, topCol, {}});
        cube.append(sf::Vertex{right, topCol, {}});
        cube.append(sf::Vertex{frontTop, topCol, {}});
        cube.append(sf::Vertex{top, topCol, {}});
        cube.append(sf::Vertex{frontTop, topCol, {}});
        cube.append(sf::Vertex{left, topCol, {}});

        // Left face (medium slate)
        const sf::Color leftCol(48, 86, 136, 235);
        cube.append(sf::Vertex{left, leftCol, {}});
        cube.append(sf::Vertex{frontTop, leftCol, {}});
        cube.append(sf::Vertex{frontBot, leftCol, {}});
        cube.append(sf::Vertex{left, leftCol, {}});
        cube.append(sf::Vertex{frontBot, leftCol, {}});
        cube.append(sf::Vertex{leftBot, leftCol, {}});

        // Right face (deep indigo)
        const sf::Color rightCol(28, 52, 92, 235);
        cube.append(sf::Vertex{frontTop, rightCol, {}});
        cube.append(sf::Vertex{right, rightCol, {}});
        cube.append(sf::Vertex{rightBot, rightCol, {}});
        cube.append(sf::Vertex{frontTop, rightCol, {}});
        cube.append(sf::Vertex{rightBot, rightCol, {}});
        cube.append(sf::Vertex{frontBot, rightCol, {}});

        // Glowing cyan vertical slice plane cutting diagonally through cube
        const sf::Color sliceCol(128, 238, 255, 220);
        const sf::Vector2f s0{c.x - 24.f, top.y - 6.f};
        const sf::Vector2f s1{c.x + 24.f, top.y + 6.f};
        const sf::Vector2f s2{c.x + 24.f, frontBot.y + 6.f};
        const sf::Vector2f s3{c.x - 24.f, frontBot.y - 6.f};

        cube.append(sf::Vertex{s0, sf::Color(76, 201, 240, 45), {}});
        cube.append(sf::Vertex{s1, sf::Color(76, 201, 240, 45), {}});
        cube.append(sf::Vertex{s2, sf::Color(76, 201, 240, 110), {}});
        cube.append(sf::Vertex{s0, sf::Color(76, 201, 240, 45), {}});
        cube.append(sf::Vertex{s2, sf::Color(76, 201, 240, 110), {}});
        cube.append(sf::Vertex{s3, sf::Color(76, 201, 240, 110), {}});

        // Slice laser rim
        cube.append(sf::Vertex{{c.x - 3.f, top.y + 4.5f}, sliceCol, {}});
        cube.append(sf::Vertex{{c.x + 3.f, top.y + 4.5f}, sliceCol, {}});
        cube.append(sf::Vertex{{c.x + 3.f, frontBot.y - 3.f}, sliceCol, {}});
        cube.append(sf::Vertex{{c.x - 3.f, top.y + 4.5f}, sliceCol, {}});
        cube.append(sf::Vertex{{c.x + 3.f, frontBot.y - 3.f}, sliceCol, {}});
        cube.append(sf::Vertex{{c.x - 3.f, frontBot.y - 3.f}, sliceCol, {}});

        target.draw(cube);
    }
}

MenuState::MenuState(AssetManager& assets, std::queue<StateRequest>& stateRequests)
    : State(assets, stateRequests),
      backdrop(false, false)
{
    sf::Sprite background(assets.getTexture("assets/images/menu_background.png"));
    const sf::Vector2u textureSize = background.getTexture().getSize();
    background.setScale({
        Display::virtualResolution.x / static_cast<float>(textureSize.x),
        Display::virtualResolution.y / static_cast<float>(textureSize.y)
    });
    sprites.push_back(std::move(background));

    Button playButton(
        sf::RectangleShape(),
        UITheme::accentHover,
        UITheme::accent,
        [&] {
            sf::Text t(assets.getFont("assets/fonts/NotoSansSC.ttf"), "PLAY", 45);
            t.setFillColor(UITheme::buttonText);
            return t;
        }(),
        assets
    );
    playButton.setPosition({960.f, 615.f});
    playButton.setSize({435.f, 87.f});
    buttons.push_back(playButton);

    Button settingsButton(
        sf::RectangleShape(),
        UITheme::secondaryButtonHover,
        UITheme::secondaryButton,
        sf::Text(assets.getFont("assets/fonts/NotoSansSC.ttf"), "SETTINGS", 33),
        assets
    );
    settingsButton.setPosition({960.f, 732.f});
    settingsButton.setSize({435.f, 75.f});
    settingsButton.setSecondaryStyle();
    buttons.push_back(settingsButton);

    sf::Text title = UITheme::makeText(assets, "3D Flatformer", 75, UITheme::text);
    UITheme::centerText(title, {960.f, 387.f});
    texts.push_back(title);

    sf::Text subtitle = UITheme::makeText(
        assets,
        "solve the puzzle and find the path",
        24,
        UITheme::accent
    );
    UITheme::centerText(subtitle, {960.f, 456.f});
    texts.push_back(subtitle);

    panel = UITheme::makePanel({510.f, 192.f}, {900.f, 651.f});
    assets.playMusic("assets/sounds/bgm_menu.wav", 52.f, 1.f);
}

void MenuState::processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window)
{
    if (!event)
        return;

    if (const auto* mousePressed = event->getIf<sf::Event::MouseButtonPressed>())
    {
        if (mousePressed->button == sf::Mouse::Button::Left)
        {
            const sf::Vector2f mousePosition = Display::mousePosition(window);
            if (buttons[0].isHovered(mousePosition))
            {
                assets.playSound("assets/sounds/ui_click.wav", 85.f);
                stateRequests.push(
                    StateRequest(StateRequest::Type::Pop, StateID::Null)
                );
                stateRequests.push(
                    StateRequest(StateRequest::Type::Push, StateID::LevelSelect)
                );
            }
            else if (buttons[1].isHovered(mousePosition))
            {
                assets.playSound("assets/sounds/ui_click.wav", 85.f);
                stateRequests.push(
                    StateRequest(StateRequest::Type::Push, StateID::Settings)
                );
            }
        }
    }
    else if (const auto* keyPressed = event->getIf<sf::Event::KeyPressed>())
    {
        if (keyPressed->scancode == sf::Keyboard::Scan::Enter
            || keyPressed->scancode == sf::Keyboard::Scan::Space)
        {
            assets.playSound("assets/sounds/ui_click.wav", 85.f);
            stateRequests.push(
                StateRequest(StateRequest::Type::Pop, StateID::Null)
            );
            stateRequests.push(
                StateRequest(StateRequest::Type::Push, StateID::LevelSelect)
            );
        }
    }
}

void MenuState::update(float dt, sf::RenderWindow& window)
{
    assets.playMusic("assets/sounds/bgm_menu.wav", 52.f, 1.f);
    elapsed += std::clamp(dt, 0.f, 0.05f);
    backdrop.update(dt);
    const sf::Vector2f mousePosition = Display::mousePosition(window);
    for (auto& button : buttons)
        button.update(mousePosition);
}

void MenuState::render(sf::RenderWindow& window)
{
    const sf::View previousView = window.getView();
    sf::View menuView = window.getView();
    window.setView(menuView);

    for (auto& sprite : sprites)
        window.draw(sprite);

    backdrop.renderParticlesOnly(window, Display::virtualResolution);

    UIStyle::drawPanel(window, {{510.f, 192.f}, {900.f, 651.f}});
    drawSliceCubeEmblem(window, {960.f, 279.f}, elapsed);
    UIStyle::drawDivider(window, 960.f, 507.f, 630.f);

    for (auto& button : buttons)
        button.render(window);
    for (auto& text : texts)
        UIStyle::drawTextWithShadow(window, text);

    window.setView(previousView);
}
