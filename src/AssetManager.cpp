#include "AssetManager.hpp"

#include <algorithm>
#include <array>
#include <cmath>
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

AssetManager::~AssetManager()
{
    stopAllLoopingSounds();
    loopingSounds.clear();
    activeSounds.clear();
    music.stop();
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

std::filesystem::path AssetManager::getConfigPath(const std::string& filename)
{
    const std::filesystem::path exeDir = getExecutableDirectory();
    if (!exeDir.empty())
        return exeDir / filename;
    return std::filesystem::path(filename);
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

sf::SoundBuffer& AssetManager::getSoundBuffer(const std::string& path)
{
    auto it = soundBuffers.find(path);
    if (it != soundBuffers.end())
    {
        return *it->second;
    }

    auto buffer = std::make_unique<sf::SoundBuffer>();
    const std::filesystem::path assetPath = resolvePath(path);
    if (!buffer->loadFromFile(assetPath))
    {
        throw std::runtime_error(
            "Failed to load sound: " + path
        );
    }

    sf::SoundBuffer& reference = *buffer;
    soundBuffers.emplace(path, std::move(buffer));
    return reference;
}

void AssetManager::playSound(
    const std::string& path,
    float volume,
    float pitch,
    float minInterval
)
{
    if (minInterval > 0.f)
    {
        auto it = lastPlayedTimes.find(path);
        if (it != lastPlayedTimes.end() && (audioElapsed - it->second) < minInterval)
            return;
    }

    activeSounds.erase(
        std::remove_if(
            activeSounds.begin(),
            activeSounds.end(),
            [](const std::unique_ptr<sf::Sound>& s)
            {
                return !s || s->getStatus() == sf::SoundSource::Status::Stopped;
            }
        ),
        activeSounds.end()
    );

    if (activeSounds.size() >= 32)
    {
        activeSounds.front()->stop();
        activeSounds.erase(activeSounds.begin());
    }

    auto sound = std::make_unique<sf::Sound>(getSoundBuffer(path));
    sound->setVolume(std::clamp(volume, 0.f, 100.f));
    sound->setPitch(std::clamp(pitch, 0.25f, 4.f));
    sound->play();

    lastPlayedTimes[path] = audioElapsed;
    activeSounds.push_back(std::move(sound));
}

void AssetManager::setLoopingSound(
    const std::string& path,
    bool active,
    float maxVolume,
    float fadeSpeed
)
{
    auto it = loopingSounds.find(path);
    if (it == loopingSounds.end())
    {
        if (!active)
            return;

        LoopingSoundEntry entry;
        entry.sound = std::make_unique<sf::Sound>(getSoundBuffer(path));
        entry.sound->setLooping(true);
        entry.sound->setVolume(0.f);
        entry.currentVolume = 0.f;
        entry.targetVolume = std::clamp(maxVolume, 0.f, 100.f);
        entry.fadeSpeed = std::max(fadeSpeed, 1.f);
        entry.sound->play();
        loopingSounds.emplace(path, std::move(entry));
        return;
    }

    LoopingSoundEntry& entry = it->second;
    entry.fadeSpeed = std::max(fadeSpeed, 1.f);
    if (active)
    {
        entry.targetVolume = std::clamp(maxVolume, 0.f, 100.f);
        if (entry.sound && entry.sound->getStatus() == sf::SoundSource::Status::Stopped)
        {
            entry.currentVolume = 0.f;
            entry.sound->setVolume(0.f);
            entry.sound->play();
        }
    }
    else
    {
        entry.targetVolume = 0.f;
    }
}

void AssetManager::stopLoopingSound(const std::string& path)
{
    auto it = loopingSounds.find(path);
    if (it == loopingSounds.end())
        return;

    if (it->second.sound)
        it->second.sound->stop();
    it->second.currentVolume = 0.f;
    it->second.targetVolume = 0.f;
}

void AssetManager::stopAllLoopingSounds()
{
    for (auto& [path, entry] : loopingSounds)
    {
        (void)path;
        if (entry.sound)
            entry.sound->stop();
        entry.currentVolume = 0.f;
        entry.targetVolume = 0.f;
    }
}

void AssetManager::playMusic(
    const std::string& path,
    float baseVolume,
    float duckMultiplier
)
{
    musicBaseVolume = std::clamp(baseVolume, 0.f, 100.f);
    musicTargetMultiplier = std::clamp(duckMultiplier, 0.f, 2.f);

    if (currentMusicPath == path && music.getStatus() != sf::SoundSource::Status::Stopped)
    {
        if (music.getStatus() == sf::SoundSource::Status::Paused)
            music.play();
        return;
    }

    music.stop();
    const std::filesystem::path assetPath = resolvePath(path);
    if (!music.openFromFile(assetPath))
    {
        throw std::runtime_error(
            "Failed to load music: " + path
        );
    }

    currentMusicPath = path;
    music.setLooping(true);
    musicCurrentVolume = std::clamp(musicBaseVolume * musicTargetMultiplier * 0.25f, 0.f, 100.f);
    music.setVolume(musicCurrentVolume);
    music.play();
}

void AssetManager::setMusicDucking(float duckMultiplier)
{
    musicTargetMultiplier = std::clamp(duckMultiplier, 0.f, 2.f);
}

void AssetManager::stopMusic()
{
    music.stop();
    currentMusicPath.clear();
    musicCurrentVolume = 0.f;
}

void AssetManager::setMasterVolume(float volume)
{
    masterVolume = std::clamp(volume, 0.f, 100.f);
    sf::Listener::setGlobalVolume(masterVolume);
}

float AssetManager::getMasterVolume() const
{
    return masterVolume;
}

void AssetManager::updateAudio(float dt)
{
    const float safeDt = std::clamp(dt, 0.f, 0.1f);
    audioElapsed += safeDt;

    activeSounds.erase(
        std::remove_if(
            activeSounds.begin(),
            activeSounds.end(),
            [](const std::unique_ptr<sf::Sound>& s)
            {
                return !s || s->getStatus() == sf::SoundSource::Status::Stopped;
            }
        ),
        activeSounds.end()
    );

    for (auto& [path, entry] : loopingSounds)
    {
        (void)path;
        if (!entry.sound)
            continue;

        const float diff = entry.targetVolume - entry.currentVolume;
        const float maxStep = entry.fadeSpeed * safeDt;
        if (std::abs(diff) <= maxStep)
            entry.currentVolume = entry.targetVolume;
        else
            entry.currentVolume += (diff > 0.f ? maxStep : -maxStep);

        if (entry.targetVolume <= 0.f && entry.currentVolume <= 0.05f)
        {
            if (entry.sound->getStatus() != sf::SoundSource::Status::Stopped)
                entry.sound->stop();
            entry.currentVolume = 0.f;
        }
        else
        {
            entry.sound->setVolume(entry.currentVolume);
        }
    }

    if (music.getStatus() == sf::SoundSource::Status::Playing)
    {
        const float targetVolume = std::clamp(musicBaseVolume * musicTargetMultiplier, 0.f, 100.f);
        const float blend = 1.f - std::exp(-10.f * safeDt);
        musicCurrentVolume += (targetVolume - musicCurrentVolume) * blend;
        if (std::abs(targetVolume - musicCurrentVolume) < 0.05f)
            musicCurrentVolume = targetVolume;
        music.setVolume(musicCurrentVolume);
    }
}