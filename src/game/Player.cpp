#include "game/Player.hpp"
#include "GameSettings.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <SFML/Graphics.hpp>

namespace
{
    constexpr float maxFallSpeed = 1500.f;     // terminal velocity

    // The world is 3D but the player lives in a vertical slice plane: it passes
    // through the player's position and runs along the forward direction.
    // What the renderer draws for a cube is the cross-section of that cube with
    // the plane. The cross-section of an upright box is a rectangle whose
    // forward extent is the part of the plane's ground line that lies inside
    // the cube's footprint, and whose height is the cube's full height.
    // We compute exactly that interval (slab clipping) so collision matches
    // what is on screen at every angle.
    //
    // horizontalTouchingCounts: touching along the forward axis counts as overlap.
    // verticalTouchingCounts:   touching along the vertical axis counts as overlap.
    // A plane lying exactly on a cube face always counts as cutting the cube,
    // because the renderer draws that face as a slice.
    bool horizontalSliceOverlaps(sf::Vector2f playerSize,float playerAngle,
        sf::Vector3f candidatePosition,const Cube& cube,bool horizontalTouchingCounts)
    {
        const sf::Vector3f cubePosition = cube.getPosition();
        const sf::Vector3f cubeSize = cube.getSize();

        const float origin[2] = {candidatePosition.x,candidatePosition.y};
        const float direction[2] = {std::cos(playerAngle),std::sin(playerAngle)};
        const float minimum[2] = {cubePosition.x,cubePosition.y};
        const float maximum[2] = {cubePosition.x + cubeSize.x,cubePosition.y + cubeSize.y};

        // Forward-distance interval [sliceStart, sliceEnd] where the ground line
        // is inside the cube footprint, measured from candidatePosition.
        float sliceStart = -std::numeric_limits<float>::infinity();
        float sliceEnd = std::numeric_limits<float>::infinity();
        for (int axis = 0; axis < 2; ++axis)
        {
            if (std::abs(direction[axis]) < 1e-6f)
            {
                // Line runs parallel to this pair of faces.
                if (origin[axis] < minimum[axis] || origin[axis] > maximum[axis])
                    return false;
                continue;
            }

            float first = (minimum[axis] - origin[axis]) / direction[axis];
            float second = (maximum[axis] - origin[axis]) / direction[axis];
            if (first > second)
                std::swap(first,second);
            sliceStart = std::max(sliceStart,first);
            sliceEnd = std::min(sliceEnd,second);
        }

        if (sliceStart > sliceEnd)
            return false;

        return horizontalTouchingCounts
            ? sliceEnd >= 0 && sliceStart <= playerSize.x
            : sliceStart < sliceEnd && sliceEnd > 0 && sliceStart < playerSize.x;
    }

    bool overlaps(sf::Vector2f playerSize,float playerAngle,sf::Vector3f candidatePosition,const Cube& cube,
        bool horizontalTouchingCounts,bool verticalTouchingCounts)
    {
        if (!horizontalSliceOverlaps(playerSize,playerAngle,candidatePosition,cube,horizontalTouchingCounts))
            return false;

        const sf::Vector3f cubePosition = cube.getPosition();
        const sf::Vector3f cubeSize = cube.getSize();
        const float playerBottom = candidatePosition.z;
        const float playerTop = candidatePosition.z + playerSize.y;
        const float cubeBottom = cubePosition.z;
        const float cubeTop = cubePosition.z + cubeSize.z;
        return verticalTouchingCounts
            ? playerTop >= cubeBottom && playerBottom <= cubeTop
            : playerTop > cubeBottom && playerBottom < cubeTop;
    }

    bool overlapsAny(sf::Vector2f playerSize,float playerAngle,sf::Vector3f candidatePosition,
        const std::vector<std::unique_ptr<Cube>>& cubes)
    {
        for (const auto& cube:cubes)
        {
            if (overlaps(playerSize,playerAngle,candidatePosition,*cube,false,false))
                return true;
        }
        return false;
    }

    // Moves horizontally with per-axis wall sliding when diagonal movement is blocked.
    void moveHorizontalWithSlide(sf::Vector2f playerSize,float playerAngle,
        sf::Vector3f& position,float moveX,float moveY,
        const std::vector<std::unique_ptr<Cube>>& cubes)
    {
        sf::Vector3f candidatePosition = position + sf::Vector3f(moveX,moveY,0);
        if (!overlapsAny(playerSize,playerAngle,candidatePosition,cubes))
        {
            position = candidatePosition;
            return;
        }

        if (moveX != 0.f)
        {
            candidatePosition = position + sf::Vector3f(moveX,0,0);
            if (!overlapsAny(playerSize,playerAngle,candidatePosition,cubes))
            {
                position = candidatePosition;
                return;
            }
        }

        if (moveY != 0.f)
        {
            candidatePosition = position + sf::Vector3f(0,moveY,0);
            if (!overlapsAny(playerSize,playerAngle,candidatePosition,cubes))
                position = candidatePosition;
        }
    }
}

Player::Player(sf::Vector3f _position,sf::Vector2f _size):
size(_size),
angle(0.0),
isOnGround(true),
upSpeed(0),
forwardSpeed(0),
upAcceleration(0),
forwardAcceleration(0),
gravity(1000),
jumpStrength(600),
moveSpeed(300),
rotationSpeed(2.5)
{
    setPosition(_position);
}

void Player::processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window)
{
    ;
}

void Player::update(float dt)
{
    ;
}

void Player::update(float dt,const std::vector<std::unique_ptr<Cube>>& cubes)
{
    dt = std::min(dt,maxFrameTime);
    if (dt <= 0)
        return;

    applyControls(dt,cubes);

    const int steps = std::max(1,static_cast<int>(std::ceil(dt / maxSubStepTime)));
    const float stepDt = dt / static_cast<float>(steps);
    for (int step = 0; step < steps; ++step)
        stepPhysics(stepDt,cubes);
}

void Player::applyControls(
    float dt,
    const std::vector<std::unique_ptr<Cube>>& cubes,
    bool allowJump,
    bool allowRotate,
    bool ignoreLeftMouse,
    bool ignoreRightMouse,
    bool allowMove
)
{
    if (isOnGround)
        coyoteTimer = coyoteDuration;
    else
        coyoteTimer = std::max(0.f, coyoteTimer - dt);

    // Opposite keys cancel out instead of right winning.
    forwardSpeed = 0;
    if (allowMove)
    {
        if (GameSettings::isActionPressed(GameSettings::KeyAction::MoveLeft, ignoreLeftMouse, ignoreRightMouse))
            forwardSpeed -= moveSpeed;
        if (GameSettings::isActionPressed(GameSettings::KeyAction::MoveRight, ignoreLeftMouse, ignoreRightMouse))
            forwardSpeed += moveSpeed;
    }

    // Rotation is collision-checked; revert if it would put us inside a cube.
    float turnInput = 0.f;
    if (allowRotate)
    {
        if (GameSettings::isActionPressed(GameSettings::KeyAction::RotateLeft, ignoreLeftMouse, ignoreRightMouse))
            turnInput += 1.f;
        if (GameSettings::isActionPressed(GameSettings::KeyAction::RotateRight, ignoreLeftMouse, ignoreRightMouse))
            turnInput -= 1.f;
    }

    rotatingActive = (turnInput != 0.f);
    rotationDirection = turnInput;
    rotationBlocked = false;
    rotationBlockedTimer = std::max(0.f, rotationBlockedTimer - dt);

    if (rotatingActive)
    {
        if (turnInput != lastTurnDirection)
        {
            turnHoldTime = 0.f;
            lastTurnDirection = turnInput;
        }

        // Fine turn ramp: quick taps nudge the slice precisely, holding ramps
        // up to full rotation speed for fast mid-air Neo arcs.
        constexpr float fineTurnStartFactor = 0.45f;
        constexpr float fineTurnRampDuration = 0.085f;
        const float rampT = std::clamp(turnHoldTime / fineTurnRampDuration, 0.f, 1.f);
        const float speedFactor = fineTurnStartFactor + (1.f - fineTurnStartFactor) * rampT;

        const float newAngle = angle + turnInput * rotationSpeed * speedFactor * dt;
        if (!overlapsAny(size, newAngle, position, cubes))
        {
            angle = newAngle;
            turnHoldTime = std::min(turnHoldTime + dt, fineTurnRampDuration);
        }
        else
        {
            rotationBlocked = true;
            rotationBlockedTimer = 0.35f;
        }
    }
    else
    {
        turnHoldTime = 0.f;
        lastTurnDirection = 0.f;
    }

    if (allowJump
        && GameSettings::isActionPressed(GameSettings::KeyAction::Jump, ignoreLeftMouse, ignoreRightMouse)
        && (isOnGround || coyoteTimer > 0.f))
    {
        upSpeed = jumpStrength;
        isOnGround = false;
        coyoteTimer = 0.f;
    }
}

Player::MovingCubeStep Player::captureMovingCubeStep(const Cube& cube) const
{
    const sf::Vector3f cubePosition = cube.getPosition();
    const float cubeTop = cubePosition.z + cube.getSize().z;
    const bool wasStandingOn = isOnGround
        && upSpeed <= 0.f
        && std::abs(position.z - cubeTop) <= 0.05f
        && horizontalSliceOverlaps(size,angle,position,cube,false);
    const bool wasOverlapping = overlaps(size,angle,position,cube,false,false);
    return MovingCubeStep{&cube,cubePosition,wasStandingOn,wasOverlapping};
}

void Player::resolveMovingCubes(const std::vector<MovingCubeStep>& movingCubes,
    const std::vector<std::unique_ptr<Cube>>& cubes)
{
    for (const MovingCubeStep& entry:movingCubes)
    {
        const Cube& cube = *entry.cube;
        const sf::Vector3f newPosition = cube.getPosition();
        const sf::Vector3f movement = newPosition - entry.oldPosition;
        if (movement.x == 0.f && movement.y == 0.f && movement.z == 0.f)
            continue;

        const sf::Vector3f cubeSize = cube.getSize();
        const float oldTop = entry.oldPosition.z + cubeSize.z;
        const float newTop = newPosition.z + cubeSize.z;
        const float oldBottom = entry.oldPosition.z;
        const float newBottom = newPosition.z;

        if (entry.wasStandingOn)
        {
            // Snap to exact cubeTop first so floating-point drift never leaves
            // the player embedded below the platform and blocks horizontal carry.
            sf::Vector3f verticalCandidate = position;
            verticalCandidate.z = newTop;
            if (!overlapsAny(size,angle,verticalCandidate,cubes))
                position.z = newTop;

            if (movement.x != 0.f || movement.y != 0.f)
                moveHorizontalWithSlide(size,angle,position,movement.x,movement.y,cubes);
            continue;
        }

        if (entry.wasOverlapping || !overlaps(size,angle,position,cube,false,false))
            continue;

        if (movement.z > 0.f && position.z >= oldTop - 0.5f)
        {
            sf::Vector3f landingCandidate = position;
            landingCandidate.z = newTop;
            if (!overlapsAny(size,angle,landingCandidate,cubes))
            {
                position.z = newTop;
                if (upSpeed < 0.f)
                    upSpeed = 0.f;
                isOnGround = true;
                if (movement.x != 0.f || movement.y != 0.f)
                    moveHorizontalWithSlide(size,angle,position,movement.x,movement.y,cubes);
            }
        }
        else if (movement.z < 0.f && position.z + size.y <= oldBottom + 0.5f)
        {
            sf::Vector3f ceilingCandidate = position;
            ceilingCandidate.z = newBottom - size.y;
            if (!overlapsAny(size,angle,ceilingCandidate,cubes))
            {
                position.z = ceilingCandidate.z;
                if (upSpeed > 0.f)
                    upSpeed = 0.f;
            }
        }
        else if (movement.x != 0.f || movement.y != 0.f)
        {
            moveHorizontalWithSlide(size,angle,position,movement.x,movement.y,cubes);
            if (overlaps(size,angle,position,cube,false,false))
            {
                const float length = std::hypot(movement.x,movement.y);
                if (length > 0.f)
                {
                    moveHorizontalWithSlide(
                        size,
                        angle,
                        position,
                        movement.x / length * 0.01f,
                        movement.y / length * 0.01f,
                        cubes
                    );
                }
            }
        }
    }
}

void Player::stepPhysics(float stepDt,const std::vector<std::unique_ptr<Cube>>& cubes)
{
    upSpeed -= gravity * stepDt;
    upSpeed = std::max(upSpeed,-maxFallSpeed);

    const float moveX = std::cos(angle) * forwardSpeed * stepDt;
    const float moveY = std::sin(angle) * forwardSpeed * stepDt;
    moveHorizontalWithSlide(size,angle,position,moveX,moveY,cubes);

    sf::Vector3f candidatePosition = position + sf::Vector3f(0,0,upSpeed * stepDt);
    isOnGround = false;

    bool landing = false;
    bool blocked = false;
    float landingHeight = 0;
    for (const auto& cube:cubes)
    {
        const sf::Vector3f cubePosition = cube->getPosition();
        const sf::Vector3f cubeSize = cube->getSize();
        const float cubeTop = cubePosition.z + cubeSize.z;

        // Landing: horizontal touching counts as support. The player is an
        // infinitely thin line sideways, so standing exactly on a cube's
        // edge line must still count as standing on it.
        if (upSpeed <= 0 && position.z >= cubeTop
            && overlaps(size,angle,candidatePosition,*cube,true,false))
        {
            landingHeight = landing ? std::max(landingHeight,cubeTop) : cubeTop;
            landing = true;
        }
        // Ceiling / embedded: only a real (strict) overlap blocks.
        else if (overlaps(size,angle,candidatePosition,*cube,false,false))
        {
            blocked = true;
        }
    }

    if (landing)
    {
        position.z = landingHeight;
        upSpeed = 0;
        isOnGround = true;
    }
    else if (blocked)
    {
        // Hit a ceiling (or embedded in a side): stop vertical motion only.
        upSpeed = 0;
    }
    else
    {
        position = candidatePosition;
    }
}

void Player::render(sf::RenderWindow& window) const
{
    ;
}

sf::Vector2f Player::getSize() const
{
    return size;
}

float Player::getAngle() const
{
    return angle;
}

bool Player::getIsOnGround() const
{
    return isOnGround;
}

float Player::getUpSpeed() const
{
    return upSpeed;
}

float Player::getForwardSpeed() const
{
    return forwardSpeed;
}

bool Player::isRotating() const
{
    return rotatingActive;
}

bool Player::isRotationBlocked() const
{
    return rotationBlocked;
}

float Player::getRotationDirection() const
{
    return rotationDirection;
}

float Player::getRotationBlockedTimer() const
{
    return rotationBlockedTimer;
}

bool Player::collidesWith(const Cube& cube) const
{
    return overlaps(size,angle,position,cube,true,true);
}

bool Player::hurtboxCollidesWith(const Cube& cube) const
{
    const float insetX = size.x * hurtboxInsetRatio;
    const float insetY = size.y * hurtboxInsetRatio;
    const sf::Vector2f hurtboxSize(size.x - 2.f * insetX, size.y - 2.f * insetY);
    if (hurtboxSize.x <= 0.f || hurtboxSize.y <= 0.f)
        return false;

    // Shift along the forward slice ray so the hurtbox stays centered inside the hitbox.
    const sf::Vector3f hurtboxPosition(
        position.x + std::cos(angle) * insetX,
        position.y + std::sin(angle) * insetX,
        position.z + insetY
    );
    return overlaps(hurtboxSize, angle, hurtboxPosition, cube, false, false);
}