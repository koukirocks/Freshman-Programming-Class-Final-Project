#pragma once

#include "AssetManager.hpp"
#include "UITheme.hpp"

#include <SFML/Graphics.hpp>

#include <cstdint>
#include <vector>

namespace UIStyle
{
    void drawBackdropGradient(sf::RenderTarget& target, sf::Vector2f size);

    void drawPanel(
        sf::RenderTarget& target,
        sf::FloatRect bounds,
        sf::Color accentColor = UITheme::accent,
        bool drawShadow = true
    );

    void drawDivider(
        sf::RenderTarget& target,
        float centerX,
        float y,
        float width,
        sf::Color accentColor = UITheme::accent
    );

    void drawTextWithShadow(
        sf::RenderTarget& target,
        const sf::Text& text,
        sf::Vector2f shadowOffset = {2.f, 3.f},
        sf::Color shadowColor = sf::Color(4, 8, 18, 210)
    );

    void drawBadge(
        sf::RenderTarget& target,
        sf::FloatRect bounds,
        sf::Color fillTop,
        sf::Color fillBottom,
        sf::Color borderColor
    );

    class AmbientBackdrop
    {
    public:
        explicit AmbientBackdrop(bool includeMountains = true, bool goldenSparkles = false);

        void update(float dt);
        void render(sf::RenderTarget& target, sf::Vector2f size) const;
        void renderParticlesOnly(sf::RenderTarget& target, sf::Vector2f size) const;

    private:
        struct Star
        {
            float x = 0.f;
            float y = 0.f;
            float size = 2.f;
            float phase = 0.f;
            float speed = 1.f;
            std::uint8_t baseAlpha = 180;
            bool crossFlare = false;
        };

        struct Mote
        {
            sf::Vector2f position;
            sf::Vector2f velocity;
            float size = 2.f;
            float phase = 0.f;
            sf::Color color;
        };

        std::vector<Star> stars;
        std::vector<Mote> motes;
        bool showMountains = true;
        bool goldMode = false;
        float elapsed = 0.f;
    };
}
