#include "Game.hpp"
#include "GameSettings.hpp"
#include "UITheme.hpp"

Game::Game()
    : window(
        sf::VideoMode({1920, 1080}),
        "3D Flatformer",
        sf::Style::Titlebar | sf::Style::Close | sf::Style::Resize
    ),
    assets(),
    stateStack(
        assets
    )
{
    GameSettings::loadKeyConfig();
    GameSettings::loadSoundConfig();
    assets.setMasterVolume(static_cast<float>(GameSettings::soundVolume));
    window.setFramerateLimit(60);
    Display::setView(window,Display::virtualCenter);
    stateStack.push(stateStack.createState(StateID::Menu));
}

void Game::run()
{
    sf::Clock clock;

    while (window.isOpen())
    {
        float dt = clock.restart().asSeconds();
        while (const std::optional event = window.pollEvent())
        {
            if (const auto* resized = event->getIf<sf::Event::Resized>())
            {
                Display::setView(window,Display::virtualCenter);
            }
            stateStack.processEvent(event,window);
            if (event->is<sf::Event::Closed>())
            {   
                window.close();
            }
        }
        Display::setView(window,Display::virtualCenter);
        stateStack.update(dt,window);
        assets.updateAudio(dt);
        window.clear(UITheme::background);
        stateStack.render(window);
        window.display();
    }
}