#pragma once

#include "game/GameObject.hpp"
#include "game/Cube.hpp"

#include <SFML/Graphics.hpp>
#include <vector>

class Player : public GameObject
{
public:
    struct MovingCubeStep
    {
        const Cube* cube = nullptr;
        sf::Vector3f oldPosition;
        bool wasStandingOn = false;
        bool wasOverlapping = false;
    };

    static constexpr float maxFrameTime = 0.05f;       // longest dt we accept in one frame
    static constexpr float maxSubStepTime = 1.f / 240.f; // collision is tested at least this often
    static constexpr float hurtboxInsetRatio = 0.1f;   // inset per side for hazard checks
    static constexpr float coyoteDuration = 0.085f;    // ~5 coyote frames at 60 FPS

    virtual ~Player() = default;
    
    Player(sf::Vector3f _position,sf::Vector2f _size);
    
    void processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window);
    void update(float dt) override;
    void update(float dt,const std::vector<std::unique_ptr<Cube>>& cubes);
    void applyControls(
        float dt,
        const std::vector<std::unique_ptr<Cube>>& cubes,
        bool allowJump = true,
        bool allowRotate = true,
        bool ignoreLeftMouse = false,
        bool ignoreRightMouse = false,
        bool allowMove = true
    );
    MovingCubeStep captureMovingCubeStep(const Cube& cube) const;
    void resolveMovingCubes(const std::vector<MovingCubeStep>& movingCubes,
        const std::vector<std::unique_ptr<Cube>>& cubes);
    void stepPhysics(float stepDt,const std::vector<std::unique_ptr<Cube>>& cubes);
    void render(sf::RenderWindow& window) const;

    sf::Vector2f getSize() const;
    float getAngle() const;
    bool getIsOnGround() const;
    float getUpSpeed() const;
    float getForwardSpeed() const;
    bool isRotating() const;
    bool isRotationBlocked() const;
    float getRotationDirection() const;
    float getRotationBlockedTimer() const;
    bool collidesWith(const Cube& cube) const;
    bool hurtboxCollidesWith(const Cube& cube) const;

protected:
    float angle;
    sf::Vector2f size;
    bool isOnGround;
    float upSpeed,forwardSpeed;
    float upAcceleration,forwardAcceleration;
    float gravity;
    float jumpStrength;
    float moveSpeed;
    float rotationSpeed;
    bool rotatingActive = false;
    bool rotationBlocked = false;
    float rotationDirection = 0.f;
    float rotationBlockedTimer = 0.f;
    float turnHoldTime = 0.f;
    float lastTurnDirection = 0.f;
    float coyoteTimer = 0.f;
};