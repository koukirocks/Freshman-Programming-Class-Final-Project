#pragma once

#include "State.hpp"
#include "game/Level.hpp"
#include "game/LevelRenderer.hpp"
#include "game/Player.hpp"
#include "game/FinishCube.hpp"

#include <memory>
#include <vector>

class LevelState : public State
{
private:
    LevelData level;
    std::vector<std::unique_ptr<Cube>> cubes;
    std::vector<std::unique_ptr<Cube>> spikes;
    std::unique_ptr<FinishCube> finishCube;
    Player player;
    LevelRenderer levelRenderer;
    sf::Vector3f cameraPosition;
    float cameraAngle;
    sf::View worldView;
    bool cameraInitialized;
    int levelIndex;
    bool instructionsShown;
    bool restartRequested;
    bool deathPending;
    bool fastRestart;
    bool shakeOnDeath;
    float deathElapsed;
    float fadeInElapsed;
    bool freeCameraMode;
    bool draggingFreeCamera;
    sf::Vector2f freeCameraLastMouse;
    bool ignoreHeldLeftMouse;
    bool ignoreHeldRightMouse;
    float cameraFacingSign;
    float oppositeHoldTime;
    float lookAheadOffset;
    float verticalAnchorZ;
    float levelTime;
    int earnedStars;
    sf::RectangleShape timerPanel;
    sf::Text timerCaption;
    sf::Text timerText;
    sf::Text deathCaption;
    sf::Text deathText;
    sf::RectangleShape anglePanel;
    sf::Text angleText;
    sf::ConvexShape angleIndicator;
    sf::Text radarCaption;
    sf::Text radarModeText;
    sf::Text rotationBlockedText;
    sf::Text freeCameraText;

public:
    static void clearInstructionHistory();

    LevelState(AssetManager& assets,std::queue<StateRequest>& stateRequests,int levelIndex);
    ~LevelState() override;
    void processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window) override;
    void update(float dt,sf::RenderWindow& window) override;
    void render(sf::RenderWindow& window) override;
    void onResume() override;
};