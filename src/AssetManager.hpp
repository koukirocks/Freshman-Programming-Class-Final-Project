#pragma once

#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>

#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class AssetManager
{
public:
    AssetManager() = default;
    ~AssetManager();

    AssetManager(const AssetManager&) = delete;
    AssetManager& operator=(const AssetManager&) = delete;

    static std::filesystem::path resolvePath(const std::filesystem::path& path);
    static std::filesystem::path getConfigPath(const std::string& filename);

    sf::Texture& getTexture(const std::string& path);
    sf::Font& getFont(const std::string& path);
    sf::SoundBuffer& getSoundBuffer(const std::string& path);

    void playSound(
        const std::string& path,
        float volume = 75.f,
        float pitch = 1.f,
        float minInterval = 0.f
    );
    void setLoopingSound(
        const std::string& path,
        bool active,
        float maxVolume = 50.f,
        float fadeSpeed = 320.f
    );
    void stopLoopingSound(const std::string& path);
    void stopAllLoopingSounds();

    void playMusic(const std::string& path, float baseVolume = 36.f, float duckMultiplier = 1.f);
    void setMusicDucking(float duckMultiplier);
    void stopMusic();

    void setMasterVolume(float volume);
    float getMasterVolume() const;

    void updateAudio(float dt);

private:
    struct LoopingSoundEntry
    {
        std::unique_ptr<sf::Sound> sound;
        float currentVolume = 0.f;
        float targetVolume = 0.f;
        float fadeSpeed = 320.f;
    };

    std::unordered_map<std::string, std::unique_ptr<sf::Texture>> textures;
    std::unordered_map<std::string, std::unique_ptr<sf::Font>> fonts;
    std::unordered_map<std::string, std::unique_ptr<sf::SoundBuffer>> soundBuffers;
    std::unordered_map<std::string, float> lastPlayedTimes;
    std::vector<std::unique_ptr<sf::Sound>> activeSounds;
    std::unordered_map<std::string, LoopingSoundEntry> loopingSounds;
    sf::Music music;
    std::string currentMusicPath;
    float musicBaseVolume = 36.f;
    float musicCurrentVolume = 0.f;
    float musicTargetMultiplier = 1.f;
    float masterVolume = 100.f;
    float audioElapsed = 0.f;
};