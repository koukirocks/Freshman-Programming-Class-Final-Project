#pragma once

#include "game/Cube.hpp"
#include "game/FinishCube.hpp"
#include "game/MovingCube.hpp"
#include "game/Player.hpp"

#include <SFML/Graphics.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

class LevelRenderer
{
public:
    struct SliceBounds
    {
        float left = 0.f;
        float top = 0.f;
        float width = 0.f;
        float height = 0.f;
    };

    LevelRenderer();

    void reset(const Player& player);
    void update(
        float dt,
        const Player& player,
        const std::vector<std::unique_ptr<Cube>>& cubes,
        const std::vector<std::unique_ptr<Cube>>& spikes,
        const FinishCube& finishCube,
        bool deathPending,
        bool shakeOnDeath
    );

    void renderWorld(
        sf::RenderTarget& target,
        const sf::View& worldView,
        const Player& player,
        const std::vector<std::unique_ptr<Cube>>& cubes,
        const std::vector<std::unique_ptr<Cube>>& spikes,
        const FinishCube& finishCube,
        bool deathPending
    ) const;

    void renderScreenOverlay(
        sf::RenderTarget& target,
        sf::Vector2f shakeOffset
    ) const;

private:
    struct Particle
    {
        sf::Vector2f position;
        sf::Vector2f velocity;
        sf::Color color;
        float age = 0.f;
        float lifetime = 1.f;
        float startSize = 4.f;
        float endSize = 0.f;
        float gravity = 0.f;
        bool additive = false;
    };

    struct Star
    {
        float x = 0.f;
        float y = 0.f;
        float size = 1.5f;
        float phase = 0.f;
        float speed = 1.f;
        std::uint8_t baseAlpha = 180;
        bool crossFlare = false;
    };

    struct AmbientMote
    {
        sf::Vector2f position;
        sf::Vector2f velocity;
        float radius = 2.f;
        float phase = 0.f;
        std::uint8_t alpha = 80;
    };

    sf::Texture stoneTexture;
    sf::Texture movingTexture;
    sf::Texture magmaTexture;
    sf::Texture finishTexture;
    sf::Texture glowTexture;

    std::vector<Star> stars;
    std::vector<AmbientMote> ambientMotes;
    std::vector<Particle> worldParticles;

    float elapsedTime = 0.f;
    float facingSign = 1.f;
    sf::Vector2f playerScale{1.f, 1.f};
    float playerTiltDegrees = 0.f;
    bool wasOnGround = true;
    bool wasDead = false;
    float prevUpSpeed = 0.f;
    float runDustTimer = 0.f;
    float emberTimer = 0.f;
    float sparkleTimer = 0.f;
    float blinkTimer = 0.f;

    static constexpr std::size_t scarfSegments = 6;
    std::array<sf::Vector2f, scarfSegments> scarfNodes{};
    bool scarfInitialized = false;

    void buildTextures();
    void initBackground();
    void spawnBurst(
        sf::Vector2f origin,
        int count,
        sf::Color baseColor,
        float minSpeed,
        float maxSpeed,
        float minLife,
        float maxLife,
        float startSize,
        float gravity,
        bool additive
    );

    void renderParallaxBackground(
        sf::RenderTarget& target,
        const sf::View& worldView
    ) const;

    void renderMovingRail(
        sf::RenderTarget& target,
        const MovingCube& movingCube,
        sf::Vector3f playerPosition,
        float playerAngle
    ) const;

    void renderObstacleUnion(
        sf::RenderTarget& target,
        const std::vector<SliceBounds>& slices
    ) const;

    void renderMovingSlice(
        sf::RenderTarget& target,
        const MovingCube& movingCube,
        const SliceBounds& bounds,
        float playerAngle
    ) const;

    void renderMagmaUnion(
        sf::RenderTarget& target,
        const std::vector<SliceBounds>& slices
    ) const;

    void renderFinishSlice(
        sf::RenderTarget& target,
        const SliceBounds& bounds
    ) const;

    void renderPlayer(
        sf::RenderTarget& target,
        const Player& player
    ) const;

    void renderParticles(sf::RenderTarget& target) const;

    void drawGlow(
        sf::RenderTarget& target,
        sf::Vector2f center,
        float radius,
        sf::Color color
    ) const;
};
