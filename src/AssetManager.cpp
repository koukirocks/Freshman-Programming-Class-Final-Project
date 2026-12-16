#include "AssetManager.hpp"

#include <array>
#include <stdexcept>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace
{
    std::filesystem::path getExecutableDirectory()
    {
#ifdef _WIN32
        std::wstring buffer(MAX_PATH, L'\0');
        while (true)
        {
            const DWORD length = GetModuleFileNameW(
                nullptr,
                buffer.data(),
                static_cast<DWORD>(buffer.size())
            );
            if (length == 0)
                return {};
            if (length < buffer.size())
            {
                buffer.resize(length);
                return std::filesystem::path(buffer).parent_path();
            }
            buffer.resize(buffer.size() * 2);
        }
#else
        return {};
#endif
    }
}

std::filesystem::path AssetManager::resolvePath(const std::filesystem::path& path)
{
    if (path.empty() || path.is_absolute())
        return path;

    std::error_code ec;
    const std::array<std::filesystem::path, 3> relativeParents = {
        ".",
        "..",
        std::filesystem::path("..") / ".."
    };

    for (const auto& parent : relativeParents)
    {
        const std::filesystem::path candidate =
            parent == "." ? path : (parent / path);
        if (std::filesystem::exists(candidate, ec))
            return candidate;
    }

    const std::filesystem::path exeDir = getExecutableDirectory();
    if (!exeDir.empty())
    {
        for (const auto& parent : relativeParents)
        {
            const std::filesystem::path candidate =
                parent == "." ? (exeDir / path) : (exeDir / parent / path);
            if (std::filesystem::exists(candidate, ec))
                return candidate;
        }
    }

    return path;
}

sf::Texture& AssetManager::getTexture(const std::string& path)
{
    auto it = textures.find(path);

    if (it != textures.end())
    {
        return *it->second;
    }

    auto texture = std::make_unique<sf::Texture>();

    const std::filesystem::path assetPath = resolvePath(path);
    if (!texture->loadFromFile(assetPath.string()))
    {
        throw std::runtime_error(
            "Failed to load texture: " + path
        );
    }
    texture->setSmooth(false);

    sf::Texture& reference = *texture;

    textures.emplace(path, std::move(texture));

    return reference;
}

sf::Font& AssetManager::getFont(const std::string& path)
{
    auto it = fonts.find(path);

    if (it != fonts.end())
    {
        return *it->second;
    }

    auto font = std::make_unique<sf::Font>();

    const std::filesystem::path assetPath = resolvePath(path);
    if (!font->openFromFile(assetPath.string()))
    {
        throw std::runtime_error(
            "Failed to load font: " + path
        );
    }

    sf::Font& reference = *font;

    fonts.emplace(path, std::move(font));

    return reference;
}