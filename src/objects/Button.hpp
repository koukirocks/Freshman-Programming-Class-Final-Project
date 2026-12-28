#pragma once

#include "AssetManager.hpp"

#include <SFML/Graphics.hpp>
#include <string>
#include <variant>

class Button
{
private:
    std::variant<sf::RectangleShape, sf::CircleShape> shape;
    sf::Color hoveredColor, normalColor;
    sf::Color currentFillColor;
    sf::Color borderColor{76, 201, 240};
    sf::Color normalTextColor{8, 17, 31};
    sf::Color hoveredTextColor{8, 17, 31};
    bool hasCustomHoveredTextColor = false;
    AssetManager* assets = nullptr;
    sf::Text text;
    bool hovered = false;
    bool enabled = true;

public:
    Button(
        std::variant<sf::RectangleShape, sf::CircleShape> _shape,
        sf::Color _hoveredColor,
        sf::Color _normalColor,
        sf::Text _text,
        AssetManager& assets);

    bool isHovered(sf::Vector2f mousePosition);
    bool isHovered() const;
    void setEnabled(bool _enabled);
    bool isEnabled() const;
    void setPosition(sf::Vector2f position);
    void setSize(sf::Vector2f position);
    void setRadius(float radius);
    void setButtonColor(sf::Color color);
    void setTextColor(sf::Color color);
    void setTextHoverColor(sf::Color color);
    void setBorderColor(sf::Color color);
    void setSecondaryStyle();
    void setLockedStyle();
    void syncHover(sf::Vector2f mousePosition);
    void update(sf::Vector2f mousePosition);
    void render(sf::RenderWindow& window);
};
