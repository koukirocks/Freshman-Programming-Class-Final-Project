#include "UIStyle.hpp"

#include "Display.hpp"

#include <algorithm>
#include <cmath>
#include <random>

namespace
{
    constexpr float pi = 3.14159265358979323846f;

    std::uint32_t hashInt(int x, std::uint32_t seed)
    {
        std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u + seed * 1442695041u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return h ^ (h >> 16);
    }

    void appendQuad(
        sf::VertexArray& verts,
        float left,
        float top,
        float width,
        float height,
        sf::Color topColor,
        sf::Color bottomColor
    )
    {
        if (width <= 0.f || height <= 0.f)
            return;

        const float right = left + width;
        const float bottom = top + height;

        verts.append(sf::Vertex{{left, top}, topColor, {}});
        verts.append(sf::Vertex{{right, top}, topColor, {}});
        verts.append(sf::Vertex{{right, bottom}, bottomColor, {}});

        verts.append(sf::Vertex{{left, top}, topColor, {}});
        verts.append(sf::Vertex{{right, bottom}, bottomColor, {}});
        verts.append(sf::Vertex{{left, bottom}, bottomColor, {}});
    }

    void appendSolidQuad(
        sf::VertexArray& verts,
        float left,
        float top,
        float width,
        float height,
        sf::Color color
    )
    {
        appendQuad(verts, left, top, width, height, color, color);
    }
}

namespace UIStyle
{
    void drawBackdropGradient(sf::RenderTarget& target, sf::Vector2f size)
    {
        sf::VertexArray sky(sf::PrimitiveType::Triangles);
        const float midY = size.y * 0.56f;
        const sf::Color top(6, 12, 26);
        const sf::Color mid(13, 27, 52);
        const sf::Color low(22, 46, 82);

        appendQuad(sky, 0.f, 0.f, size.x, midY, top, mid);
        appendQuad(sky, 0.f, midY, size.x, size.y - midY, mid, low);
        target.draw(sky);
    }

    void drawPanel(
        sf::RenderTarget& target,
        sf::FloatRect bounds,
        sf::Color accentColor,
        bool drawShadow
    )
    {
        sf::VertexArray verts(sf::PrimitiveType::Triangles);
        const float x = bounds.position.x;
        const float y = bounds.position.y;
        const float w = bounds.size.x;
        const float h = bounds.size.y;

        if (drawShadow)
        {
            appendSolidQuad(verts, x + 6.f, y + 8.f, w, h, sf::Color(3, 7, 15, 130));
            appendSolidQuad(verts, x + 3.f, y + 4.f, w, h, sf::Color(4, 8, 18, 150));
        }

        // Main frosted twilight gradient body
        appendQuad(
            verts,
            x,
            y,
            w,
            h,
            sf::Color(18, 36, 66, 240),
            sf::Color(10, 20, 40, 246)
        );

        // Subtle upper sheen band
        const float sheenH = std::min(28.f, h * 0.25f);
        appendQuad(
            verts,
            x + 2.f,
            y + 2.f,
            w - 4.f,
            sheenH,
            sf::Color(130, 220, 255, 22),
            sf::Color(130, 220, 255, 0)
        );

        // Outer dark border (2px)
        const sf::Color outerDark(5, 10, 20, 255);
        appendSolidQuad(verts, x, y, w, 2.f, outerDark);
        appendSolidQuad(verts, x, y + h - 2.f, w, 2.f, outerDark);
        appendSolidQuad(verts, x, y + 2.f, 2.f, h - 4.f, outerDark);
        appendSolidQuad(verts, x + w - 2.f, y + 2.f, 2.f, h - 4.f, outerDark);

        // Inner accent rim (2px)
        const sf::Color innerBorder(accentColor.r, accentColor.g, accentColor.b, 175);
        appendSolidQuad(verts, x + 2.f, y + 2.f, w - 4.f, 2.f, innerBorder);
        appendSolidQuad(verts, x + 2.f, y + h - 4.f, w - 4.f, 2.f, sf::Color(accentColor.r, accentColor.g, accentColor.b, 95));
        appendSolidQuad(verts, x + 2.f, y + 4.f, 2.f, h - 8.f, sf::Color(accentColor.r, accentColor.g, accentColor.b, 130));
        appendSolidQuad(verts, x + w - 4.f, y + 4.f, 2.f, h - 8.f, sf::Color(accentColor.r, accentColor.g, accentColor.b, 130));

        // Top bright specular edge
        appendSolidQuad(verts, x + 4.f, y + 4.f, w - 8.f, 1.f, sf::Color(210, 248, 255, 110));

        // Tactical pixel corner brackets
        const float bracketLen = std::min(16.f, std::min(w, h) * 0.22f);
        const float bt = 3.f;
        const sf::Color cornerCol(
            static_cast<std::uint8_t>(std::min(255, static_cast<int>(accentColor.r) + 55)),
            static_cast<std::uint8_t>(std::min(255, static_cast<int>(accentColor.g) + 35)),
            static_cast<std::uint8_t>(std::min(255, static_cast<int>(accentColor.b) + 15)),
            245
        );

        // Top-left
        appendSolidQuad(verts, x + 2.f, y + 2.f, bracketLen, bt, cornerCol);
        appendSolidQuad(verts, x + 2.f, y + 2.f, bt, bracketLen, cornerCol);
        // Top-right
        appendSolidQuad(verts, x + w - 2.f - bracketLen, y + 2.f, bracketLen, bt, cornerCol);
        appendSolidQuad(verts, x + w - 2.f - bt, y + 2.f, bt, bracketLen, cornerCol);
        // Bottom-left
        appendSolidQuad(verts, x + 2.f, y + h - 2.f - bt, bracketLen, bt, cornerCol);
        appendSolidQuad(verts, x + 2.f, y + h - 2.f - bracketLen, bt, bracketLen, cornerCol);
        // Bottom-right
        appendSolidQuad(verts, x + w - 2.f - bracketLen, y + h - 2.f - bt, bracketLen, bt, cornerCol);
        appendSolidQuad(verts, x + w - 2.f - bt, y + h - 2.f - bracketLen, bt, bracketLen, cornerCol);

        target.draw(verts);
    }

    void drawDivider(
        sf::RenderTarget& target,
        float centerX,
        float y,
        float width,
        sf::Color accentColor
    )
    {
        sf::VertexArray verts(sf::PrimitiveType::Triangles);
        const float halfW = width * 0.5f;
        const sf::Color edgeCol(accentColor.r, accentColor.g, accentColor.b, 0);
        const sf::Color midCol(accentColor.r, accentColor.g, accentColor.b, 210);

        // Left fade-in bar
        verts.append(sf::Vertex{{centerX - halfW, y - 1.f}, edgeCol, {}});
        verts.append(sf::Vertex{{centerX - 8.f, y - 1.f}, midCol, {}});
        verts.append(sf::Vertex{{centerX - 8.f, y + 1.f}, midCol, {}});
        verts.append(sf::Vertex{{centerX - halfW, y - 1.f}, edgeCol, {}});
        verts.append(sf::Vertex{{centerX - 8.f, y + 1.f}, midCol, {}});
        verts.append(sf::Vertex{{centerX - halfW, y + 1.f}, edgeCol, {}});

        // Right fade-out bar
        verts.append(sf::Vertex{{centerX + 8.f, y - 1.f}, midCol, {}});
        verts.append(sf::Vertex{{centerX + halfW, y - 1.f}, edgeCol, {}});
        verts.append(sf::Vertex{{centerX + halfW, y + 1.f}, edgeCol, {}});
        verts.append(sf::Vertex{{centerX + 8.f, y - 1.f}, midCol, {}});
        verts.append(sf::Vertex{{centerX + halfW, y + 1.f}, edgeCol, {}});
        verts.append(sf::Vertex{{centerX + 8.f, y + 1.f}, midCol, {}});

        // Center diamond node
        const float r = 4.5f;
        const sf::Color coreCol(220, 250, 255, 245);
        verts.append(sf::Vertex{{centerX, y - r}, coreCol, {}});
        verts.append(sf::Vertex{{centerX + r, y}, midCol, {}});
        verts.append(sf::Vertex{{centerX, y + r}, midCol, {}});
        verts.append(sf::Vertex{{centerX, y - r}, coreCol, {}});
        verts.append(sf::Vertex{{centerX, y + r}, midCol, {}});
        verts.append(sf::Vertex{{centerX - r, y}, midCol, {}});

        target.draw(verts);
    }

    void drawTextWithShadow(
        sf::RenderTarget& target,
        const sf::Text& text,
        sf::Vector2f shadowOffset,
        sf::Color shadowColor
    )
    {
        sf::Text shadow = text;
        shadow.setFillColor(shadowColor);
        shadow.setPosition(text.getPosition() + shadowOffset);
        target.draw(shadow);
        target.draw(text);
    }

    void drawBadge(
        sf::RenderTarget& target,
        sf::FloatRect bounds,
        sf::Color fillTop,
        sf::Color fillBottom,
        sf::Color borderColor
    )
    {
        sf::VertexArray verts(sf::PrimitiveType::Triangles);
        const float x = bounds.position.x;
        const float y = bounds.position.y;
        const float w = bounds.size.x;
        const float h = bounds.size.y;

        appendSolidQuad(verts, x + 2.f, y + 3.f, w, h, sf::Color(4, 8, 18, 135));
        appendQuad(verts, x, y, w, h, fillTop, fillBottom);

        appendSolidQuad(verts, x, y, w, 2.f, borderColor);
        appendSolidQuad(verts, x, y + h - 2.f, w, 2.f, sf::Color(borderColor.r, borderColor.g, borderColor.b, 140));
        appendSolidQuad(verts, x, y + 2.f, 2.f, h - 4.f, sf::Color(borderColor.r, borderColor.g, borderColor.b, 180));
        appendSolidQuad(verts, x + w - 2.f, y + 2.f, 2.f, h - 4.f, sf::Color(borderColor.r, borderColor.g, borderColor.b, 180));

        target.draw(verts);
    }

    AmbientBackdrop::AmbientBackdrop(bool includeMountains, bool goldenSparkles)
        : showMountains(includeMountains),
          goldMode(goldenSparkles)
    {
        std::mt19937 rng(goldenSparkles ? 0x601D123 : 0xA1B2C3D);
        std::uniform_real_distribution<float> distX(0.f, Display::virtualResolution.x);
        std::uniform_real_distribution<float> distY(0.f, Display::virtualResolution.y);
        std::uniform_real_distribution<float> distPhase(0.f, 2.f * pi);
        std::uniform_real_distribution<float> distSpeed(1.2f, 3.2f);
        std::uniform_int_distribution<int> distAlpha(85, 220);

        stars.reserve(56);
        for (int i = 0; i < 56; ++i)
        {
            stars.push_back(Star{
                distX(rng),
                distY(rng) * 0.72f,
                (i % 7 == 0) ? 3.f : 2.f,
                distPhase(rng),
                distSpeed(rng),
                static_cast<std::uint8_t>(distAlpha(rng)),
                (i % 10 == 0)
            });
        }

        std::uniform_real_distribution<float> moteVX(-14.f, 10.f);
        std::uniform_real_distribution<float> moteVY(goldenSparkles ? -34.f : 12.f, goldenSparkles ? -14.f : 28.f);
        std::uniform_real_distribution<float> moteSize(2.f, 4.f);

        motes.reserve(38);
        for (int i = 0; i < 38; ++i)
        {
            sf::Color c = goldenSparkles
                ? ((i % 3 == 0) ? sf::Color(255, 232, 130, 185) : sf::Color(255, 198, 76, 155))
                : sf::Color(186, 234, 255, static_cast<std::uint8_t>(55 + (i % 5) * 22));

            motes.push_back(Mote{
                {distX(rng), distY(rng)},
                {moteVX(rng), moteVY(rng)},
                moteSize(rng),
                distPhase(rng),
                c
            });
        }
    }

    void AmbientBackdrop::update(float dt)
    {
        const float stepDt = std::clamp(dt, 0.f, 0.05f);
        elapsed += stepDt;

        for (auto& m : motes)
        {
            m.position += m.velocity * stepDt;
            if (m.position.x < 0.f)
                m.position.x += Display::virtualResolution.x;
            else if (m.position.x > Display::virtualResolution.x)
                m.position.x -= Display::virtualResolution.x;

            if (m.position.y < 0.f)
                m.position.y += Display::virtualResolution.y;
            else if (m.position.y > Display::virtualResolution.y)
                m.position.y -= Display::virtualResolution.y;
        }
    }

    void AmbientBackdrop::render(sf::RenderTarget& target, sf::Vector2f size) const
    {
        drawBackdropGradient(target, size);

        // Twinkling stars
        sf::VertexArray starVerts(sf::PrimitiveType::Triangles);
        for (const auto& s : stars)
        {
            const float pulse = 0.55f + 0.45f * std::sin(elapsed * s.speed + s.phase);
            const std::uint8_t alpha = static_cast<std::uint8_t>(static_cast<float>(s.baseAlpha) * pulse);
            const sf::Color sc(185, 232, 255, alpha);
            appendSolidQuad(starVerts, s.x - s.size * 0.5f, s.y - s.size * 0.5f, s.size, s.size, sc);
            if (s.crossFlare)
            {
                const sf::Color flare(140, 215, 255, static_cast<std::uint8_t>(alpha * 0.45f));
                appendSolidQuad(starVerts, s.x - s.size * 1.6f, s.y - 0.5f, s.size * 3.2f, 1.f, flare);
                appendSolidQuad(starVerts, s.x - 0.5f, s.y - s.size * 1.6f, 1.f, s.size * 3.2f, flare);
            }
        }
        target.draw(starVerts);

        if (showMountains)
        {
            auto drawRidge = [&](float span, float baseY, float amp, sf::Color fill, sf::Color rim, std::uint32_t seed)
            {
                sf::VertexArray ridge(sf::PrimitiveType::Triangles);
                const int count = static_cast<int>(std::ceil(size.x / span)) + 1;
                auto yAt = [&](int idx) -> float
                {
                    const float n = static_cast<float>(hashInt(idx, seed) % 1000u) / 1000.f;
                    return baseY + (0.5f - n) * amp;
                };
                for (int i = 0; i < count; ++i)
                {
                    const float x0 = static_cast<float>(i) * span;
                    const float x1 = static_cast<float>(i + 1) * span;
                    const float y0 = yAt(i);
                    const float y1 = yAt(i + 1);

                    ridge.append(sf::Vertex{{x0, y0}, fill, {}});
                    ridge.append(sf::Vertex{{x1, y1}, fill, {}});
                    ridge.append(sf::Vertex{{x1, size.y}, fill, {}});

                    ridge.append(sf::Vertex{{x0, y0}, fill, {}});
                    ridge.append(sf::Vertex{{x1, size.y}, fill, {}});
                    ridge.append(sf::Vertex{{x0, size.y}, fill, {}});

                    ridge.append(sf::Vertex{{x0, y0}, rim, {}});
                    ridge.append(sf::Vertex{{x1, y1}, rim, {}});
                    ridge.append(sf::Vertex{{x1, y1 + 2.f}, rim, {}});

                    ridge.append(sf::Vertex{{x0, y0}, rim, {}});
                    ridge.append(sf::Vertex{{x1, y1 + 2.f}, rim, {}});
                    ridge.append(sf::Vertex{{x0, y0 + 2.f}, rim, {}});
                }
                target.draw(ridge);
            };

            drawRidge(190.f, size.y * 0.64f, 130.f, sf::Color(15, 31, 60), sf::Color(48, 92, 144, 90), 51u);
            drawRidge(150.f, size.y * 0.77f, 105.f, sf::Color(11, 22, 44), sf::Color(62, 122, 178, 105), 89u);
        }

        renderParticlesOnly(target, size);
    }

    void AmbientBackdrop::renderParticlesOnly(sf::RenderTarget& target, sf::Vector2f size) const
    {
        (void)size;
        sf::VertexArray moteVerts(sf::PrimitiveType::Triangles);
        for (const auto& m : motes)
        {
            const float sway = std::sin(elapsed * 1.6f + m.phase) * 8.f;
            appendSolidQuad(
                moteVerts,
                m.position.x + sway - m.size * 0.5f,
                m.position.y - m.size * 0.5f,
                m.size,
                m.size,
                m.color
            );
        }
        if (goldMode)
        {
            sf::RenderStates addStates;
            addStates.blendMode = sf::BlendAdd;
            target.draw(moteVerts, addStates);
        }
        else
        {
            target.draw(moteVerts);
        }
    }
}
