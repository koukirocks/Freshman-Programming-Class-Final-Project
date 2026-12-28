#pragma once

#include "AssetManager.hpp"

#include <SFML/Window/Event.hpp>
#include <SFML/Window/Keyboard.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <fstream>
#include <sstream>
#include <string>

namespace GameSettings
{
    enum class Difficulty
    {
        Easy,
        Normal,
        Hard,
        Extreme
    };

    enum class MinimapMode
    {
        Off,
        TerrainOnly,
        Full
    };

    enum class KeyAction
    {
        MoveLeft = 0,
        MoveRight,
        Jump,
        RotateLeft,
        RotateRight,
        SpeedUpPlatforms,
        Restart,
        CameraLeft,
        CameraRight,
        CameraUp,
        CameraDown,
        Count
    };

    inline constexpr std::size_t keyActionCount = static_cast<std::size_t>(KeyAction::Count);
    inline constexpr std::size_t keySlotsPerAction = 2;

    inline Difficulty difficulty = Difficulty::Normal;
    inline bool difficultyChosen = false;
    inline MinimapMode minimapMode = MinimapMode::TerrainOnly;
    inline bool showAngleIndicator = true;
    inline bool showRotationFeedback = true;
    inline int soundVolume = 100;

    using ActionKeyBindings = std::array<sf::Keyboard::Key, keySlotsPerAction>;
    using KeyBindingsArray = std::array<ActionKeyBindings, keyActionCount>;

    inline constexpr KeyBindingsArray defaultKeyBindings()
    {
        return {{
            {sf::Keyboard::Key::A,      sf::Keyboard::Key::Unknown}, // MoveLeft
            {sf::Keyboard::Key::D,      sf::Keyboard::Key::Unknown}, // MoveRight
            {sf::Keyboard::Key::Space,  sf::Keyboard::Key::W},       // Jump
            {sf::Keyboard::Key::Q,      sf::Keyboard::Key::Unknown}, // RotateLeft
            {sf::Keyboard::Key::E,      sf::Keyboard::Key::Unknown}, // RotateRight
            {sf::Keyboard::Key::LShift, sf::Keyboard::Key::Unknown}, // SpeedUpPlatforms
            {sf::Keyboard::Key::R,      sf::Keyboard::Key::Unknown}, // Restart
            {sf::Keyboard::Key::Left,   sf::Keyboard::Key::Unknown}, // CameraLeft
            {sf::Keyboard::Key::Right,  sf::Keyboard::Key::Unknown}, // CameraRight
            {sf::Keyboard::Key::Up,     sf::Keyboard::Key::Unknown}, // CameraUp
            {sf::Keyboard::Key::Down,   sf::Keyboard::Key::Unknown}  // CameraDown
        }};
    }

    inline KeyBindingsArray keyBindings = defaultKeyBindings();

    inline sf::Keyboard::Key getKey(KeyAction action, std::size_t slot = 0)
    {
        const std::size_t index = static_cast<std::size_t>(action);
        if (index >= keyActionCount || slot >= keySlotsPerAction)
            return sf::Keyboard::Key::Unknown;
        return keyBindings[index][slot];
    }

    inline void setKey(KeyAction action, sf::Keyboard::Key key, std::size_t slot = 0)
    {
        if (key == sf::Keyboard::Key::Escape)
            return;

        const std::size_t index = static_cast<std::size_t>(action);
        if (index >= keyActionCount || slot >= keySlotsPerAction)
            return;

        // Primary slot always keeps a valid key; secondary slot can be cleared.
        if (key == sf::Keyboard::Key::Unknown)
        {
            if (slot > 0)
                keyBindings[index][slot] = sf::Keyboard::Key::Unknown;
            return;
        }

        const sf::Keyboard::Key previous = keyBindings[index][slot];
        if (previous == key)
            return;

        for (std::size_t i = 0; i < keyActionCount; ++i)
        {
            for (std::size_t s = 0; s < keySlotsPerAction; ++s)
            {
                if ((i != index || s != slot) && keyBindings[i][s] == key)
                {
                    keyBindings[i][s] = previous;
                    keyBindings[index][slot] = key;
                    return;
                }
            }
        }
        keyBindings[index][slot] = key;
    }

    inline bool hasCustomKeyBindings()
    {
        return keyBindings != defaultKeyBindings();
    }

    inline void resetKeyBindings()
    {
        keyBindings = defaultKeyBindings();
    }

    inline bool isActionPressed(KeyAction action)
    {
        const std::size_t index = static_cast<std::size_t>(action);
        if (index >= keyActionCount)
            return false;
        for (sf::Keyboard::Key key : keyBindings[index])
        {
            if (key != sf::Keyboard::Key::Unknown && sf::Keyboard::isKeyPressed(key))
                return true;
        }
        return false;
    }

    inline bool matchesAction(KeyAction action, const sf::Event::KeyPressed& event)
    {
        const std::size_t index = static_cast<std::size_t>(action);
        if (index >= keyActionCount)
            return false;
        const sf::Keyboard::Key localized =
            (event.code == sf::Keyboard::Key::Unknown && event.scancode != sf::Keyboard::Scan::Unknown)
                ? sf::Keyboard::localize(event.scancode)
                : event.code;
        if (localized == sf::Keyboard::Key::Unknown)
            return false;
        for (sf::Keyboard::Key target : keyBindings[index])
        {
            if (target != sf::Keyboard::Key::Unknown && localized == target)
                return true;
        }
        return false;
    }

    inline std::string actionId(KeyAction action)
    {
        switch (action)
        {
            case KeyAction::MoveLeft:         return "move_left";
            case KeyAction::MoveRight:        return "move_right";
            case KeyAction::Jump:             return "jump";
            case KeyAction::RotateLeft:       return "rotate_left";
            case KeyAction::RotateRight:      return "rotate_right";
            case KeyAction::SpeedUpPlatforms: return "speed_up_platforms";
            case KeyAction::Restart:          return "restart";
            case KeyAction::CameraLeft:       return "camera_left";
            case KeyAction::CameraRight:      return "camera_right";
            case KeyAction::CameraUp:         return "camera_up";
            case KeyAction::CameraDown:       return "camera_down";
            case KeyAction::Count:            break;
        }
        return "";
    }

    inline std::string actionLabel(KeyAction action)
    {
        switch (action)
        {
            case KeyAction::MoveLeft:         return "MOVE LEFT";
            case KeyAction::MoveRight:        return "MOVE RIGHT";
            case KeyAction::Jump:             return "JUMP";
            case KeyAction::RotateLeft:       return "ROTATE LEFT";
            case KeyAction::RotateRight:      return "ROTATE RIGHT";
            case KeyAction::SpeedUpPlatforms: return "FAST PLATFORMS";
            case KeyAction::Restart:          return "RESTART LEVEL";
            case KeyAction::CameraLeft:       return "CAMERA LEFT";
            case KeyAction::CameraRight:      return "CAMERA RIGHT";
            case KeyAction::CameraUp:         return "CAMERA UP";
            case KeyAction::CameraDown:       return "CAMERA DOWN";
            case KeyAction::Count:            break;
        }
        return "";
    }

    inline std::string keyLabel(sf::Keyboard::Key key)
    {
        using Key = sf::Keyboard::Key;
        switch (key)
        {
            case Key::A: return "A";
            case Key::B: return "B";
            case Key::C: return "C";
            case Key::D: return "D";
            case Key::E: return "E";
            case Key::F: return "F";
            case Key::G: return "G";
            case Key::H: return "H";
            case Key::I: return "I";
            case Key::J: return "J";
            case Key::K: return "K";
            case Key::L: return "L";
            case Key::M: return "M";
            case Key::N: return "N";
            case Key::O: return "O";
            case Key::P: return "P";
            case Key::Q: return "Q";
            case Key::R: return "R";
            case Key::S: return "S";
            case Key::T: return "T";
            case Key::U: return "U";
            case Key::V: return "V";
            case Key::W: return "W";
            case Key::X: return "X";
            case Key::Y: return "Y";
            case Key::Z: return "Z";
            case Key::Num0: return "0";
            case Key::Num1: return "1";
            case Key::Num2: return "2";
            case Key::Num3: return "3";
            case Key::Num4: return "4";
            case Key::Num5: return "5";
            case Key::Num6: return "6";
            case Key::Num7: return "7";
            case Key::Num8: return "8";
            case Key::Num9: return "9";
            case Key::Escape: return "ESC";
            case Key::LControl: return "LCTRL";
            case Key::LShift: return "LSHIFT";
            case Key::LAlt: return "LALT";
            case Key::LSystem: return "LSYS";
            case Key::RControl: return "RCTRL";
            case Key::RShift: return "RSHIFT";
            case Key::RAlt: return "RALT";
            case Key::RSystem: return "RSYS";
            case Key::Menu: return "MENU";
            case Key::LBracket: return "[";
            case Key::RBracket: return "]";
            case Key::Semicolon: return ";";
            case Key::Comma: return ",";
            case Key::Period: return ".";
            case Key::Apostrophe: return "'";
            case Key::Slash: return "/";
            case Key::Backslash: return "\\";
            case Key::Grave: return "`";
            case Key::Equal: return "=";
            case Key::Hyphen: return "-";
            case Key::Space: return "SPACE";
            case Key::Enter: return "ENTER";
            case Key::Backspace: return "BACKSPACE";
            case Key::Tab: return "TAB";
            case Key::PageUp: return "PGUP";
            case Key::PageDown: return "PGDN";
            case Key::End: return "END";
            case Key::Home: return "HOME";
            case Key::Insert: return "INS";
            case Key::Delete: return "DEL";
            case Key::Add: return "NUM +";
            case Key::Subtract: return "NUM -";
            case Key::Multiply: return "NUM *";
            case Key::Divide: return "NUM /";
            case Key::Left: return "LEFT";
            case Key::Right: return "RIGHT";
            case Key::Up: return "UP";
            case Key::Down: return "DOWN";
            case Key::Numpad0: return "NUM 0";
            case Key::Numpad1: return "NUM 1";
            case Key::Numpad2: return "NUM 2";
            case Key::Numpad3: return "NUM 3";
            case Key::Numpad4: return "NUM 4";
            case Key::Numpad5: return "NUM 5";
            case Key::Numpad6: return "NUM 6";
            case Key::Numpad7: return "NUM 7";
            case Key::Numpad8: return "NUM 8";
            case Key::Numpad9: return "NUM 9";
            case Key::F1: return "F1";
            case Key::F2: return "F2";
            case Key::F3: return "F3";
            case Key::F4: return "F4";
            case Key::F5: return "F5";
            case Key::F6: return "F6";
            case Key::F7: return "F7";
            case Key::F8: return "F8";
            case Key::F9: return "F9";
            case Key::F10: return "F10";
            case Key::F11: return "F11";
            case Key::F12: return "F12";
            case Key::F13: return "F13";
            case Key::F14: return "F14";
            case Key::F15: return "F15";
            case Key::Pause: return "PAUSE";
            case Key::Unknown: break;
        }
        return "NONE";
    }

    inline void saveKeyConfig()
    {
        std::ofstream file(AssetManager::getConfigPath("key_config.cfg"), std::ios::trunc);
        if (!file.is_open())
            return;

        for (std::size_t i = 0; i < keyActionCount; ++i)
        {
            const auto action = static_cast<KeyAction>(i);
            file << actionId(action);
            for (std::size_t s = 0; s < keySlotsPerAction; ++s)
                file << ' ' << static_cast<int>(keyBindings[i][s]);
            file << '\n';
        }
    }

    inline void saveSoundConfig()
    {
        std::ofstream file(AssetManager::getConfigPath("sound_config.cfg"), std::ios::trunc);
        if (!file.is_open())
            return;

        file << "volume " << std::clamp(soundVolume, 0, 100) << '\n';
    }

    inline void loadSoundConfig()
    {
        std::ifstream file(AssetManager::getConfigPath("sound_config.cfg"));
        if (!file.is_open())
            return;

        std::string key;
        int value = 100;
        while (file >> key >> value)
        {
            if (key == "volume")
                soundVolume = std::clamp(value, 0, 100);
        }
    }

    inline void loadKeyConfig()
    {
        std::ifstream file(AssetManager::getConfigPath("key_config.cfg"));
        if (!file.is_open())
            return;

        resetKeyBindings();
        std::string line;
        while (std::getline(file, line))
        {
            if (line.empty())
                continue;
            std::istringstream stream(line);
            std::string id;
            int rawPrimary = -1;
            if (!(stream >> id >> rawPrimary))
                continue;

            int rawSecondary = static_cast<int>(sf::Keyboard::Key::Unknown);
            const bool hasSecondary = static_cast<bool>(stream >> rawSecondary);

            const auto parseKey = [](int rawCode) -> sf::Keyboard::Key {
                if (rawCode < 0 || rawCode >= static_cast<int>(sf::Keyboard::KeyCount))
                    return sf::Keyboard::Key::Unknown;
                const auto key = static_cast<sf::Keyboard::Key>(rawCode);
                return key == sf::Keyboard::Key::Escape ? sf::Keyboard::Key::Unknown : key;
            };

            const sf::Keyboard::Key primaryKey = parseKey(rawPrimary);
            const sf::Keyboard::Key secondaryKey = hasSecondary
                ? parseKey(rawSecondary)
                : sf::Keyboard::Key::Unknown;

            for (std::size_t i = 0; i < keyActionCount; ++i)
            {
                const auto action = static_cast<KeyAction>(i);
                if (actionId(action) == id)
                {
                    if (primaryKey != sf::Keyboard::Key::Unknown)
                        setKey(action, primaryKey, 0);
                    if (hasSecondary)
                        setKey(action, secondaryKey, 1);
                    else if (action == KeyAction::Jump && primaryKey != sf::Keyboard::Key::Space)
                        setKey(action, sf::Keyboard::Key::Space, 1);
                    else
                        setKey(action, sf::Keyboard::Key::Unknown, 1);
                    break;
                }
            }
        }
    }

    inline void applyDifficulty(Difficulty preset)
    {
        difficulty = preset;
        switch (preset)
        {
            case Difficulty::Easy:
                minimapMode = MinimapMode::Full;
                showAngleIndicator = true;
                showRotationFeedback = true;
                break;
            case Difficulty::Normal:
                minimapMode = MinimapMode::TerrainOnly;
                showAngleIndicator = true;
                showRotationFeedback = true;
                break;
            case Difficulty::Hard:
                minimapMode = MinimapMode::Off;
                showAngleIndicator = true;
                showRotationFeedback = false;
                break;
            case Difficulty::Extreme:
                minimapMode = MinimapMode::Off;
                showAngleIndicator = false;
                showRotationFeedback = false;
                break;
        }
    }

    inline bool matchesPreset(Difficulty preset)
    {
        switch (preset)
        {
            case Difficulty::Easy:
                return minimapMode == MinimapMode::Full
                    && showAngleIndicator
                    && showRotationFeedback;
            case Difficulty::Normal:
                return minimapMode == MinimapMode::TerrainOnly
                    && showAngleIndicator
                    && showRotationFeedback;
            case Difficulty::Hard:
                return minimapMode == MinimapMode::Off
                    && showAngleIndicator
                    && !showRotationFeedback;
            case Difficulty::Extreme:
                return minimapMode == MinimapMode::Off
                    && !showAngleIndicator
                    && !showRotationFeedback;
        }
        return false;
    }

    inline bool isCustomPreset()
    {
        return !matchesPreset(difficulty);
    }
}
