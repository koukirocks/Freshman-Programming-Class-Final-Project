#pragma once

#include <SFML/Graphics.hpp>

#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>

class AssetManager
{
public:
    static std::filesystem::path resolvePath(const std::filesystem::path& path);

    sf::Texture& getTexture(const std::string& path);
    sf::Font& getFont(const std::string& path);

private:
    std::unordered_map<std::string, std::unique_ptr<sf::Texture>> textures;
    std::unordered_map<std::string, std::unique_ptr<sf::Font>> fonts;
};