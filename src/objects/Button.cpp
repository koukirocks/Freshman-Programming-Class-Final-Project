#include "objects/Button.hpp"

#include "UITheme.hpp"

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <variant>

namespace
{
    sf::Color adjustBrightness(sf::Color c, int delta)
    {
        return sf::Color(
            static_cast<std::uint8_t>(std::clamp(static_cast<int>(c.r) + delta, 0, 255)),
            static_cast<std::uint8_t>(std::clamp(static_cast<int>(c.g) + delta, 0, 255)),
            static_cast<std::uint8_t>(std::clamp(static_cast<int>(c.b) + delta, 0, 255)),
            c.a
        );
    }

    void appendGradientQuad(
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
        appendGradientQuad(verts, left, top, width, height, color, color);
    }
}

Button::Button(
    std::variant<sf::RectangleShape, sf::CircleShape> _shape,
    sf::Color _hoveredColor,
    sf::Color _normalColor,
    sf::Text _text,
    AssetManager& assets)
    : shape(_shape),
      hoveredColor(_hoveredColor),
      normalColor(_normalColor),
      currentFillColor(_normalColor),
      assets(&assets),
      text(_text),
      hovered(false)
{
    text.setStyle(sf::Text::Bold);
    normalTextColor = text.getFillColor();
    hoveredTextColor = normalTextColor;
}

struct SisHovered
{
    sf::Vector2f mousePosition;
    bool operator()(const sf::RectangleShape& rect)
    {
        return rect.getGlobalBounds().contains(mousePosition);
    }
    bool operator()(const sf::CircleShape& circle)
    {
        const sf::Vector2f local = circle.getInverseTransform().transformPoint(mousePosition);
        const float radius = circle.getRadius();
        return local.x * local.x + local.y * local.y <= radius * radius;
    }
};

bool Button::isHovered(sf::Vector2f mousePosition)
{
    if (!enabled)
    {
        hovered = false;
        return false;
    }
    hovered = std::visit(SisHovered{mousePosition}, shape);
    return hovered;
}

bool Button::isHovered() const
{
    return hovered;
}

void Button::setEnabled(bool _enabled)
{
    enabled = _enabled;
    if (!enabled)
    {
        hovered = false;
        setButtonColor(normalColor);
        text.setFillColor(normalTextColor);
    }
}

bool Button::isEnabled() const
{
    return enabled;
}

void Button::setPosition(sf::Vector2f position)
{
    std::visit(
        [&](auto& value) {
            value.setPosition(position);
        },
        shape
    );

    const sf::FloatRect bounds = std::visit(
        [&](auto& value) {
            return value.getGlobalBounds();
        },
        shape
    );

    const sf::FloatRect textBounds = text.getLocalBounds();
    text.setOrigin({
        textBounds.position.x + textBounds.size.x / 2.f,
        textBounds.position.y + textBounds.size.y / 2.f
    });
    text.setPosition({
        bounds.position.x + bounds.size.x / 2.f,
        bounds.position.y + bounds.size.y / 2.f
    });
}

struct SsetSize
{
    sf::Vector2f size;
    void operator()(sf::RectangleShape& rect)
    {
        rect.setSize(size);
        rect.setOrigin({size.x / 2.f, size.y / 2.f});
    }
    void operator()(sf::CircleShape&)
    {
        throw std::invalid_argument("Circle tries to setSize");
    }
};

void Button::setSize(sf::Vector2f size)
{
    std::visit(SsetSize{size}, shape);

    const sf::FloatRect bounds = std::visit(
        [&](auto& value) {
            return value.getGlobalBounds();
        },
        shape
    );

    constexpr float horizontalPadding = 24.f;
    constexpr float verticalPadding = 16.f;
    constexpr unsigned int minimumTextSize = 10;
    while (text.getCharacterSize() > minimumTextSize
        && (text.getLocalBounds().size.x > size.x - horizontalPadding
            || text.getLocalBounds().size.y > size.y - verticalPadding))
    {
        text.setCharacterSize(text.getCharacterSize() - 1);
    }

    const sf::FloatRect textBounds = text.getLocalBounds();
    text.setOrigin({
        textBounds.position.x + textBounds.size.x / 2.f,
        textBounds.position.y + textBounds.size.y / 2.f
    });
    text.setPosition({
        bounds.position.x + bounds.size.x / 2.f,
        bounds.position.y + bounds.size.y / 2.f
    });
}

struct SsetRadius
{
    float radius;
    void operator()(sf::RectangleShape&)
    {
        throw std::invalid_argument("Rectangle tries to setRadius");
    }
    void operator()(sf::CircleShape& circle)
    {
        circle.setRadius(radius);
        circle.setOrigin({radius, radius});
    }
};

void Button::setRadius(float radius)
{
    std::visit(SsetRadius{radius}, shape);
}

void Button::setButtonColor(sf::Color color)
{
    currentFillColor = color;
    std::visit(
        [&](auto& value) {
            value.setFillColor(color);
        },
        shape
    );
}

void Button::setTextColor(sf::Color color)
{
    normalTextColor = color;
    if (!hasCustomHoveredTextColor)
        hoveredTextColor = color;
    text.setFillColor(color);
}

void Button::setTextHoverColor(sf::Color color)
{
    hoveredTextColor = color;
    hasCustomHoveredTextColor = true;
}

void Button::setBorderColor(sf::Color color)
{
    borderColor = color;
}

void Button::setSecondaryStyle()
{
    enabled = true;
    normalColor = UITheme::secondaryButton;
    hoveredColor = UITheme::secondaryButtonHover;
    borderColor = UITheme::accent;
    setButtonColor(normalColor);
    setTextColor(UITheme::text);
    setTextHoverColor(UITheme::accentHover);
}

void Button::setLockedStyle()
{
    normalColor = sf::Color(13, 24, 42);
    hoveredColor = normalColor;
    borderColor = sf::Color(56, 78, 112);
    setButtonColor(normalColor);
    setTextColor(sf::Color(92, 114, 148));
    setTextHoverColor(sf::Color(92, 114, 148));
    setEnabled(false);
}

void Button::syncHover(sf::Vector2f mousePosition)
{
    if (!enabled)
    {
        hovered = false;
        setButtonColor(normalColor);
        text.setFillColor(normalTextColor);
        return;
    }
    if (isHovered(mousePosition))
    {
        setButtonColor(hoveredColor);
        text.setFillColor(hoveredTextColor);
    }
    else
    {
        setButtonColor(normalColor);
        text.setFillColor(normalTextColor);
    }
}

void Button::update(sf::Vector2f mousePosition)
{
    const bool wasHovered = hovered;
    syncHover(mousePosition);
    if (!wasHovered && hovered && assets)
    {
        assets->playSound("assets/sounds/ui_hover.wav", 60.f, 1.f, 0.05f);
    }
}

void Button::render(sf::RenderWindow& window)
{
    if (const auto* rect = std::get_if<sf::RectangleShape>(&shape))
    {
        const sf::FloatRect b = rect->getGlobalBounds();
        const bool activeHover = enabled && hovered;
        const float lift = activeHover ? -2.f : 0.f;
        const float x = b.position.x;
        const float y = b.position.y + lift;
        const float w = b.size.x;
        const float h = b.size.y;

        sf::VertexArray verts(sf::PrimitiveType::Triangles);

        // Drop shadow underneath
        appendSolidQuad(verts, x + 2.f, b.position.y + 4.f, w, h, sf::Color(4, 8, 18, enabled ? 185 : 130));

        // Hover outer halo
        if (activeHover)
        {
            const sf::Color glow(borderColor.r, borderColor.g, borderColor.b, 55);
            appendSolidQuad(verts, x - 3.f, y - 3.f, w + 6.f, h + 6.f, glow);
        }

        // Main gradient body
        const sf::Color topFill = enabled
            ? adjustBrightness(currentFillColor, activeHover ? 26 : 16)
            : adjustBrightness(currentFillColor, 4);
        const sf::Color botFill = adjustBrightness(currentFillColor, enabled ? -22 : -8);
        appendGradientQuad(verts, x, y, w, h, topFill, botFill);

        // Top specular rim & bottom shadow lip
        if (enabled)
        {
            appendSolidQuad(verts, x + 2.f, y + 2.f, w - 4.f, 3.f, adjustBrightness(currentFillColor, 58));
            appendSolidQuad(verts, x + 2.f, y + h - 5.f, w - 4.f, 3.f, adjustBrightness(currentFillColor, -42));
        }

        // 2px crisp dark outer border
        const sf::Color darkBorder(6, 11, 22);
        appendSolidQuad(verts, x, y, w, 2.f, darkBorder);
        appendSolidQuad(verts, x, y + h - 2.f, w, 2.f, darkBorder);
        appendSolidQuad(verts, x, y + 2.f, 2.f, h - 4.f, darkBorder);
        appendSolidQuad(verts, x + w - 2.f, y + 2.f, 2.f, h - 4.f, darkBorder);

        // Inner accent outline on hover (or subtle border for dark secondary buttons)
        const sf::Color rim = activeHover
            ? sf::Color(215, 250, 255, 220)
            : sf::Color(borderColor.r, borderColor.g, borderColor.b, enabled ? 140 : 90);
        appendSolidQuad(verts, x + 2.f, y + 2.f, w - 4.f, 1.5f, rim);
        appendSolidQuad(verts, x + 2.f, y + h - 3.5f, w - 4.f, 1.5f, rim);
        appendSolidQuad(verts, x + 2.f, y + 3.5f, 1.5f, h - 7.f, rim);
        appendSolidQuad(verts, x + w - 3.5f, y + 3.5f, 1.5f, h - 7.f, rim);

        // Side diamond pips when hovered
        if (activeHover && w >= 48.f)
        {
            const float cy = y + h * 0.5f;
            const sf::Color pip(245, 252, 255, 235);
            const float r = 3.5f;
            const float lx = x + 10.f;
            const float rx = x + w - 10.f;

            verts.append(sf::Vertex{{lx, cy - r}, pip, {}});
            verts.append(sf::Vertex{{lx + r, cy}, pip, {}});
            verts.append(sf::Vertex{{lx, cy + r}, pip, {}});
            verts.append(sf::Vertex{{lx, cy - r}, pip, {}});
            verts.append(sf::Vertex{{lx, cy + r}, pip, {}});
            verts.append(sf::Vertex{{lx - r, cy}, pip, {}});

            verts.append(sf::Vertex{{rx, cy - r}, pip, {}});
            verts.append(sf::Vertex{{rx + r, cy}, pip, {}});
            verts.append(sf::Vertex{{rx, cy + r}, pip, {}});
            verts.append(sf::Vertex{{rx, cy - r}, pip, {}});
            verts.append(sf::Vertex{{rx, cy + r}, pip, {}});
            verts.append(sf::Vertex{{rx - r, cy}, pip, {}});
        }

        window.draw(verts);

        sf::Text drawnText = text;
        drawnText.setPosition(text.getPosition() + sf::Vector2f{0.f, lift});
        // Add subtle shadow for light-colored text
        if (drawnText.getFillColor().r > 120)
        {
            sf::Text shadow = drawnText;
            shadow.setFillColor(sf::Color(4, 8, 18, 190));
            shadow.setPosition(drawnText.getPosition() + sf::Vector2f{1.f, 2.f});
            window.draw(shadow);
        }
        window.draw(drawnText);
        return;
    }

    std::visit(
        [&](const auto& value) {
            window.draw(value);
        },
        shape
    );
    window.draw(text);
}
