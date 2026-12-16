#pragma once

#include <SFML/Graphics.hpp>

#include <array>
#include <filesystem>
#include <string>
#include <vector>

struct LevelCubeData
{
    sf::Vector3f position;
    sf::Vector3f size;
};

struct MovingCubeData
{
    sf::Vector3f position;
    sf::Vector3f size;
    sf::Vector3f travel;
    float speed;
};

struct LevelInstructionData
{
    std::string text;
    sf::Vector2f textPosition;
    unsigned int textSize;
    std::string buttonText;
    sf::Vector2f buttonPosition;
    sf::Vector2f buttonSize;
};

enum class LevelType
{
    Tutorial,
    Normal,
    Hard
};

struct LevelData
{
    LevelType type = LevelType::Normal;
    sf::Vector3f playerPosition;
    sf::Vector2f playerSize;
    std::vector<LevelCubeData> cubes;
    std::vector<MovingCubeData> movingCubes;
    std::vector<LevelCubeData> spikes;
    LevelCubeData finish;
    std::vector<LevelInstructionData> instructions;
    std::array<float, 3> starTimes;
    bool allowJump = true;
    bool allowRotate = true;
    bool allowCameraPan = true;
    bool allowRestart = true;
};

std::vector<std::filesystem::path> getLevelFiles();
LevelData loadLevel(const std::filesystem::path& path);
std::vector<LevelType> getLevelTypes(const std::vector<std::filesystem::path>& levelFiles);