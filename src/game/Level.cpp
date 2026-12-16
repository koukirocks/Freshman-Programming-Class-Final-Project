#include "game/Level.hpp"

#include "AssetManager.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace
{
    constexpr char levelDirectory[] = "assets/data/level";

    int levelNumber(const std::filesystem::path& path)
    {
        const std::string stem = path.stem().string();
        constexpr std::string_view prefix = "level";
        if (stem.size() <= prefix.size()
            || stem.compare(0, prefix.size(), prefix) != 0)
        {
            return -1;
        }

        try
        {
            std::size_t parsedLength = 0;
            const int number = std::stoi(stem.substr(prefix.size()), &parsedLength);
            return parsedLength == stem.size() - prefix.size() ? number : -1;
        }
        catch (const std::invalid_argument&)
        {
            return -1;
        }
        catch (const std::out_of_range&)
        {
            return -1;
        }
    }

    void require(bool condition,const std::string& message)
    {
        if (!condition)
            throw std::runtime_error(message);
    }

    void readQuotedString(std::istream& file,std::string& value)
    {
        file >> std::ws;
        char quote = '\0';
        require(file.get(quote) && quote == '"',"Expected a quoted string in level file");

        value.clear();
        char character = '\0';
        while (file.get(character))
        {
            if (character == '"')
                return;

            if (character == '\\')
            {
                value.push_back(character);
                if (!file.get(character))
                    break;
            }

            value.push_back(character);
        }

        throw std::runtime_error("Unterminated quoted string in level file");
    }

    void decodeEscapes(std::string& text)
    {
        std::string decoded;
        decoded.reserve(text.size());

        for (std::size_t index = 0; index < text.size(); ++index)
        {
            if (text[index] == '\\' && index + 1 < text.size())
            {
                switch (text[index + 1])
                {
                    case 'n':
                        decoded.push_back('\n');
                        ++index;
                        continue;
                    case 'r':
                        decoded.push_back('\r');
                        ++index;
                        continue;
                    case 't':
                        decoded.push_back('\t');
                        ++index;
                        continue;
                    case '\\':
                        decoded.push_back('\\');
                        ++index;
                        continue;
                }
            }

            decoded.push_back(text[index]);
        }

        text = std::move(decoded);
    }
}

std::vector<std::filesystem::path> getLevelFiles()
{
    std::vector<std::filesystem::path> paths;
    const std::filesystem::path directory = AssetManager::resolvePath(levelDirectory);

    if (!std::filesystem::exists(directory))
        return paths;

    for (const auto& entry:std::filesystem::directory_iterator(directory))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".level")
            paths.push_back(entry.path());
    }

    std::sort(paths.begin(),paths.end(),[](const auto& first,const auto& second) {
        const int firstNumber = levelNumber(first);
        const int secondNumber = levelNumber(second);
        if (firstNumber != -1 && secondNumber != -1)
            return firstNumber < secondNumber;
        if (firstNumber != -1 || secondNumber != -1)
            return firstNumber != -1;
        return first < second;
    });
    return paths;
}

LevelData loadLevel(const std::filesystem::path& path)
{
    std::ifstream file(path);
    require(file.is_open(),"Could not open level file: " + path.string());

    LevelData level;
    bool hasType = false;
    bool hasPlayerPosition = false;
    bool hasPlayerSize = false;
    bool hasFinish = false;
    bool hasStarTimes = false;
    std::string name;

    while (file >> name)
    {
        if (!name.empty() && name[0] == '#')
        {
            std::string comment;
            std::getline(file,comment);
            continue;
        }

        if (name == "player_position")
        {
            file >> level.playerPosition.x >> level.playerPosition.y >> level.playerPosition.z;
            hasPlayerPosition = true;
        }
        else if (name == "player_size")
        {
            file >> level.playerSize.x >> level.playerSize.y;
            hasPlayerSize = true;
        }
        else if (name == "instruction")
        {
            LevelInstructionData instruction;
            readQuotedString(file,instruction.text);
            file >> instruction.textPosition.x >> instruction.textPosition.y
                 >> instruction.textSize;
            readQuotedString(file,instruction.buttonText);
            file >> instruction.buttonPosition.x >> instruction.buttonPosition.y
                 >> instruction.buttonSize.x >> instruction.buttonSize.y;
            decodeEscapes(instruction.text);
            level.instructions.push_back(std::move(instruction));
        }
        else if (name == "tutorial" || name == "normal" || name == "hard")
        {
            require(!hasType, "Level has multiple type entries: " + path.string());
            hasType = true;
            if (name == "tutorial")
                level.type = LevelType::Tutorial;
            else if (name == "normal")
                level.type = LevelType::Normal;
            else
                level.type = LevelType::Hard;
        }
        else if (name == "star_times")
        {
            file >> level.starTimes[0] >> level.starTimes[1] >> level.starTimes[2];
            hasStarTimes = true;
        }
        else if (name == "disable_controls")
        {
            std::string line;
            std::getline(file, line);
            std::istringstream stream(line);
            std::string control;
            while (stream >> control)
            {
                if (control == "jump")
                    level.allowJump = false;
                else if (control == "rotate")
                    level.allowRotate = false;
                else if (control == "camera")
                    level.allowCameraPan = false;
                else if (control == "restart")
                    level.allowRestart = false;
                else
                    throw std::runtime_error("Unknown control in disable_controls: " + control);
            }
        }
        else if (name == "cube" || name == "moving_cube"
            || name == "spike" || name == "finish")
        {
            LevelCubeData cube;
            file >> cube.position.x >> cube.position.y >> cube.position.z
                 >> cube.size.x >> cube.size.y >> cube.size.z;

            if (name == "cube")
                level.cubes.push_back(cube);
            else if (name == "spike")
                level.spikes.push_back(cube);
            else if (name == "moving_cube")
            {
                MovingCubeData movingCube;
                movingCube.position = cube.position;
                movingCube.size = cube.size;
                file >> movingCube.travel.x >> movingCube.travel.y
                     >> movingCube.travel.z >> movingCube.speed;
                level.movingCubes.push_back(movingCube);
            }
            else
            {
                level.finish = cube;
                hasFinish = true;
            }
        }
        else
        {
            throw std::runtime_error("Unknown entry in level file: " + name);
        }

        require(file.good() || file.eof(),"Invalid level entry in: " + path.string());
    }

    require(hasPlayerPosition,"Level is missing player_position: " + path.string());
    require(hasPlayerSize,"Level is missing player_size: " + path.string());
    require(hasFinish,"Level is missing finish: " + path.string());
    require(!level.instructions.empty(),"Level is missing instruction: " + path.string());
    require(hasStarTimes,"Level is missing star_times: " + path.string());
    require(
        level.starTimes[0] <= level.starTimes[1]
            && level.starTimes[1] <= level.starTimes[2],
        "Level star_times must be in ascending order: " + path.string()
    );
    return level;
}

std::vector<LevelType> getLevelTypes(const std::vector<std::filesystem::path>& levelFiles)
{
    std::vector<LevelType> types;
    types.reserve(levelFiles.size());
    for (const auto& path : levelFiles)
        types.push_back(loadLevel(path).type);
    return types;
}