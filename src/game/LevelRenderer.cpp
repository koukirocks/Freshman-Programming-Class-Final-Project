#include "game/LevelRenderer.hpp"

#include "Display.hpp"
#include "GameSettings.hpp"
#include "UITheme.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>

namespace
{
    constexpr float pi = 3.14159265358979323846f;

    sf::Vector2f forwardAxis(float angle)
    {
        return {std::cos(angle), std::sin(angle)};
    }

    float dot2(sf::Vector2f a, sf::Vector2f b)
    {
        return a.x * b.x + a.y * b.y;
    }

    float forwardPosition(sf::Vector3f position, sf::Vector2f forward)
    {
        return dot2(forward, {position.x, position.y});
    }

    std::uint32_t hash2D(int x, int y, std::uint32_t seed)
    {
        std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u
            + static_cast<std::uint32_t>(y) * 668265263u
            + seed * 1442695041u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return h ^ (h >> 16);
    }

    sf::Color lerpColor(sf::Color a, sf::Color b, float t)
    {
        t = std::clamp(t, 0.f, 1.f);
        return sf::Color(
            static_cast<std::uint8_t>(a.r + (b.r - a.r) * t),
            static_cast<std::uint8_t>(a.g + (b.g - a.g) * t),
            static_cast<std::uint8_t>(a.b + (b.b - a.b) * t),
            static_cast<std::uint8_t>(a.a + (b.a - a.a) * t)
        );
    }

    void paintTexelBlock(sf::Image& img, unsigned int blockSize, unsigned int bx, unsigned int by, sf::Color c)
    {
        for (unsigned int py = 0; py < blockSize; ++py)
        {
            for (unsigned int px = 0; px < blockSize; ++px)
                img.setPixel({bx * blockSize + px, by * blockSize + py}, c);
        }
    }

    void appendQuad(
        sf::VertexArray& vertices,
        float left,
        float top,
        float width,
        float height,
        sf::Color color,
        float u0 = 0.f,
        float v0 = 0.f,
        float u1 = 0.f,
        float v1 = 0.f
    )
    {
        if (width <= 0.f || height <= 0.f)
            return;

        const float right = left + width;
        const float bottom = top + height;

        vertices.append(sf::Vertex{{left, top}, color, {u0, v0}});
        vertices.append(sf::Vertex{{right, top}, color, {u1, v0}});
        vertices.append(sf::Vertex{{right, bottom}, color, {u1, v1}});

        vertices.append(sf::Vertex{{left, top}, color, {u0, v0}});
        vertices.append(sf::Vertex{{right, bottom}, color, {u1, v1}});
        vertices.append(sf::Vertex{{left, bottom}, color, {u0, v1}});
    }

    void appendOutline(
        sf::VertexArray& vertices,
        const LevelRenderer::SliceBounds& bounds,
        float thickness,
        sf::Color color
    )
    {
        const float t = std::min(thickness, std::min(bounds.width, bounds.height) * 0.5f);
        if (t <= 0.f)
            return;

        appendQuad(vertices, bounds.left, bounds.top, bounds.width, t, color);
        appendQuad(vertices, bounds.left, bounds.top + bounds.height - t, bounds.width, t, color);
        appendQuad(vertices, bounds.left, bounds.top + t, t, bounds.height - 2.f * t, color);
        appendQuad(vertices, bounds.left + bounds.width - t, bounds.top + t, t, bounds.height - 2.f * t, color);
    }

    std::optional<LevelRenderer::SliceBounds> computeCubeSlice(
        const Cube& cube,
        sf::Vector3f playerPosition,
        float playerAngle
    )
    {
        const sf::Vector3f cubePosition = cube.getPosition();
        const sf::Vector3f cubeSize = cube.getSize();
        const sf::Vector2f forward = forwardAxis(playerAngle);
        const float origin[2] = {playerPosition.x, playerPosition.y};
        const float direction[2] = {forward.x, forward.y};
        const float minimum[2] = {cubePosition.x, cubePosition.y};
        const float maximum[2] = {
            cubePosition.x + cubeSize.x,
            cubePosition.y + cubeSize.y
        };

        float start = -std::numeric_limits<float>::infinity();
        float end = std::numeric_limits<float>::infinity();
        for (int axis = 0; axis < 2; ++axis)
        {
            if (std::abs(direction[axis]) < 1e-6f)
            {
                if (origin[axis] < minimum[axis] || origin[axis] > maximum[axis])
                    return std::nullopt;
                continue;
            }

            float first = (minimum[axis] - origin[axis]) / direction[axis];
            float second = (maximum[axis] - origin[axis]) / direction[axis];
            if (first > second)
                std::swap(first, second);
            start = std::max(start, first);
            end = std::min(end, second);
        }

        if (end <= start)
            return std::nullopt;

        return LevelRenderer::SliceBounds{
            forwardPosition(playerPosition, forward) + start,
            -(cubePosition.z + cubeSize.z),
            end - start,
            cubeSize.z
        };
    }

    struct RectilinearUnion
    {
        std::vector<float> xs;
        std::vector<float> ys;
        std::size_t nx = 0;
        std::size_t ny = 0;
        std::vector<std::uint8_t> cells;

        bool isSolid(int ix, int iy) const
        {
            if (ix < 0 || iy < 0
                || static_cast<std::size_t>(ix) >= nx
                || static_cast<std::size_t>(iy) >= ny)
            {
                return false;
            }
            return cells[static_cast<std::size_t>(iy) * nx + static_cast<std::size_t>(ix)] != 0;
        }
    };

    std::vector<float> clusterCoordinates(std::vector<float>& raw, float epsilon)
    {
        std::sort(raw.begin(), raw.end());
        std::vector<float> unique;
        for (float v : raw)
        {
            if (unique.empty() || v - unique.back() > epsilon)
                unique.push_back(v);
        }
        return unique;
    }

    std::size_t nearestCoordIndex(const std::vector<float>& coords, float value)
    {
        auto it = std::lower_bound(coords.begin(), coords.end(), value);
        if (it == coords.begin())
            return 0;
        if (it == coords.end())
            return coords.size() - 1;
        const std::size_t hi = static_cast<std::size_t>(it - coords.begin());
        const std::size_t lo = hi - 1;
        return (value - coords[lo] <= coords[hi] - value) ? lo : hi;
    }

    RectilinearUnion buildRectilinearUnion(const std::vector<LevelRenderer::SliceBounds>& slices)
    {
        RectilinearUnion grid;
        if (slices.empty())
            return grid;

        std::vector<float> rawX;
        std::vector<float> rawY;
        rawX.reserve(slices.size() * 2);
        rawY.reserve(slices.size() * 2);

        for (const auto& s : slices)
        {
            if (s.width <= 0.f || s.height <= 0.f)
                continue;
            rawX.push_back(s.left);
            rawX.push_back(s.left + s.width);
            rawY.push_back(s.top);
            rawY.push_back(s.top + s.height);
        }

        constexpr float snapEpsilon = 0.25f;
        grid.xs = clusterCoordinates(rawX, snapEpsilon);
        grid.ys = clusterCoordinates(rawY, snapEpsilon);
        if (grid.xs.size() < 2 || grid.ys.size() < 2)
            return grid;

        grid.nx = grid.xs.size() - 1;
        grid.ny = grid.ys.size() - 1;
        grid.cells.assign(grid.nx * grid.ny, 0);

        for (const auto& s : slices)
        {
            if (s.width <= 0.f || s.height <= 0.f)
                continue;
            const std::size_t ix0 = nearestCoordIndex(grid.xs, s.left);
            const std::size_t ix1 = nearestCoordIndex(grid.xs, s.left + s.width);
            const std::size_t iy0 = nearestCoordIndex(grid.ys, s.top);
            const std::size_t iy1 = nearestCoordIndex(grid.ys, s.top + s.height);

            for (std::size_t iy = iy0; iy < iy1; ++iy)
            {
                for (std::size_t ix = ix0; ix < ix1; ++ix)
                    grid.cells[iy * grid.nx + ix] = 1;
            }
        }

        return grid;
    }

    void appendUnionPerimeterOutline(
        sf::VertexArray& vertices,
        const RectilinearUnion& grid,
        float thickness,
        sf::Color color
    )
    {
        for (int iy = 0; iy < static_cast<int>(grid.ny); ++iy)
        {
            const float y0 = grid.ys[static_cast<std::size_t>(iy)];
            const float y1 = grid.ys[static_cast<std::size_t>(iy) + 1];
            const float h = y1 - y0;
            const float ty = std::min(thickness, h);

            for (int ix = 0; ix < static_cast<int>(grid.nx); ++ix)
            {
                if (!grid.isSolid(ix, iy))
                    continue;

                const float x0 = grid.xs[static_cast<std::size_t>(ix)];
                const float x1 = grid.xs[static_cast<std::size_t>(ix) + 1];
                const float w = x1 - x0;
                const float tx = std::min(thickness, w);

                const bool topOpen = !grid.isSolid(ix, iy - 1);
                const bool bottomOpen = !grid.isSolid(ix, iy + 1);
                const bool leftOpen = !grid.isSolid(ix - 1, iy);
                const bool rightOpen = !grid.isSolid(ix + 1, iy);

                if (topOpen)
                    appendQuad(vertices, x0, y0, w, ty, color);
                if (bottomOpen)
                    appendQuad(vertices, x0, y1 - ty, w, ty, color);
                if (leftOpen)
                    appendQuad(vertices, x0, y0, tx, h, color);
                if (rightOpen)
                    appendQuad(vertices, x1 - tx, y0, tx, h, color);

                // Fill 2x2 concave inner corners where two outer walls meet
                if (!leftOpen && !topOpen && !grid.isSolid(ix - 1, iy - 1))
                    appendQuad(vertices, x0, y0, tx, ty, color);
                if (!rightOpen && !topOpen && !grid.isSolid(ix + 1, iy - 1))
                    appendQuad(vertices, x1 - tx, y0, tx, ty, color);
                if (!leftOpen && !bottomOpen && !grid.isSolid(ix - 1, iy + 1))
                    appendQuad(vertices, x0, y1 - ty, tx, ty, color);
                if (!rightOpen && !bottomOpen && !grid.isSolid(ix + 1, iy + 1))
                    appendQuad(vertices, x1 - tx, y1 - ty, tx, ty, color);
            }
        }
    }
}

LevelRenderer::LevelRenderer()
{
    buildTextures();
    initBackground();
}

void LevelRenderer::buildTextures()
{
    // 1. Stone Masonry (64x64 with 4x4 texel blocks -> crisp 16x16 pixel-art tile)
    {
        sf::Image img({64u, 64u}, sf::Color(28, 42, 70));
        constexpr unsigned int texel = 4u;
        constexpr unsigned int grid = 16u;
        for (unsigned int gy = 0; gy < grid; ++gy)
        {
            const unsigned int brickRow = gy / 4u;
            const unsigned int stagger = (brickRow % 2u) * 4u;
            for (unsigned int gx = 0; gx < grid; ++gx)
            {
                const unsigned int bx = (gx + stagger) % 8u;
                const unsigned int by = gy % 4u;
                const std::uint32_t h = hash2D(static_cast<int>(gx), static_cast<int>(gy), 17u);

                sf::Color c(31, 47, 78);
                if (by == 0u || bx == 0u)
                {
                    c = sf::Color(17, 27, 47); // mortar
                }
                else if (by == 1u && bx > 0u && bx < 7u)
                {
                    c = sf::Color(44, 67, 108); // top highlight
                }
                else if (by == 3u || bx == 7u)
                {
                    c = sf::Color(22, 34, 59); // shadow edge
                }
                else if (h % 19u == 0u)
                {
                    c = sf::Color(58, 108, 146); // subtle cyan mineral speck
                }
                else if (h % 7u == 0u)
                {
                    c = sf::Color(36, 55, 90);
                }

                paintTexelBlock(img, texel, gx, gy, c);
            }
        }
        (void)stoneTexture.loadFromImage(img);
        stoneTexture.setRepeated(true);
        stoneTexture.setSmooth(false);
    }

    // 2. Kinetic Moving Platform Steel Panel (64x64, 4x4 texels)
    {
        sf::Image img({64u, 64u}, sf::Color(20, 41, 63));
        constexpr unsigned int texel = 4u;
        constexpr unsigned int grid = 16u;
        for (unsigned int gy = 0; gy < grid; ++gy)
        {
            for (unsigned int gx = 0; gx < grid; ++gx)
            {
                sf::Color c(24, 48, 72);
                const unsigned int lx = gx % 8u;
                const unsigned int ly = gy % 8u;
                if (lx == 0u || ly == 0u)
                    c = sf::Color(13, 27, 43);
                else if ((gx + gy) % 8u == 2u)
                    c = sf::Color(34, 68, 98);
                else if ((lx == 2u || lx == 6u) && (ly == 2u || ly == 6u))
                    c = sf::Color(76, 201, 240); // cyan rivet
                paintTexelBlock(img, texel, gx, gy, c);
            }
        }
        (void)movingTexture.loadFromImage(img);
        movingTexture.setRepeated(true);
        movingTexture.setSmooth(false);
    }

    // 3. Volcanic Magma (64x64, 4x4 texels)
    {
        sf::Image img({64u, 64u}, sf::Color(80, 14, 18));
        constexpr unsigned int texel = 4u;
        constexpr unsigned int grid = 16u;
        for (unsigned int gy = 0; gy < grid; ++gy)
        {
            for (unsigned int gx = 0; gx < grid; ++gx)
            {
                const float u = static_cast<float>(gx) / static_cast<float>(grid) * 2.f * pi;
                const float v = static_cast<float>(gy) / static_cast<float>(grid) * 2.f * pi;
                const float swirl = std::sin(u * 2.f + std::cos(v)) * 0.5f
                    + std::cos(v * 2.f - std::sin(u)) * 0.5f;
                const float noise = static_cast<float>(hash2D(static_cast<int>(gx), static_cast<int>(gy), 53u) % 100u) / 400.f;
                const float heat = swirl + noise;

                sf::Color c(58, 12, 16); // basalt crust
                if (heat > 0.55f)
                    c = sf::Color(255, 222, 108); // white-hot core
                else if (heat > 0.25f)
                    c = sf::Color(255, 126, 38);  // glowing orange
                else if (heat > -0.10f)
                    c = sf::Color(204, 44, 28);   // crimson magma
                else if (heat > -0.40f)
                    c = sf::Color(118, 22, 24);

                paintTexelBlock(img, texel, gx, gy, c);
            }
        }
        (void)magmaTexture.loadFromImage(img);
        magmaTexture.setRepeated(true);
        magmaTexture.setSmooth(false);
    }

    // 4. Golden Sanctuary Tile (64x64, 4x4 texels)
    {
        sf::Image img({64u, 64u}, sf::Color(115, 78, 16));
        constexpr unsigned int texel = 4u;
        constexpr unsigned int grid = 16u;
        for (unsigned int gy = 0; gy < grid; ++gy)
        {
            for (unsigned int gx = 0; gx < grid; ++gx)
            {
                const unsigned int lx = gx % 8u;
                const unsigned int ly = gy % 8u;
                sf::Color c(138, 94, 20);
                if (lx == 0u || ly == 0u)
                    c = sf::Color(84, 54, 10);
                else if (lx == 1u || ly == 1u)
                    c = sf::Color(214, 158, 42);
                else if ((lx == 3u || lx == 4u) && (ly == 3u || ly == 4u))
                    c = sf::Color(255, 228, 122); // golden rune inlay
                paintTexelBlock(img, texel, gx, gy, c);
            }
        }
        (void)finishTexture.loadFromImage(img);
        finishTexture.setRepeated(true);
        finishTexture.setSmooth(false);
    }

    // 5. Soft Radial Glow (128x128)
    {
        sf::Image img({128u, 128u}, sf::Color::Transparent);
        for (unsigned int y = 0; y < 128u; ++y)
        {
            for (unsigned int x = 0; x < 128u; ++x)
            {
                const float dx = (static_cast<float>(x) + 0.5f - 64.f) / 64.f;
                const float dy = (static_cast<float>(y) + 0.5f - 64.f) / 64.f;
                const float dist = std::sqrt(dx * dx + dy * dy);
                const float falloff = std::clamp(1.f - dist, 0.f, 1.f);
                const std::uint8_t alpha = static_cast<std::uint8_t>(std::pow(falloff, 2.3f) * 255.f);
                img.setPixel({x, y}, sf::Color(255, 255, 255, alpha));
            }
        }
        (void)glowTexture.loadFromImage(img);
        glowTexture.setSmooth(true);
    }
}

void LevelRenderer::initBackground()
{
    std::mt19937 rng(0xC31E57E);
    std::uniform_real_distribution<float> distX(0.f, Display::virtualResolution.x);
    std::uniform_real_distribution<float> distY(0.f, Display::virtualResolution.y);
    std::uniform_real_distribution<float> distPhase(0.f, 2.f * pi);
    std::uniform_real_distribution<float> distSpeed(1.2f, 3.2f);
    std::uniform_int_distribution<int> distAlpha(90, 215);

    stars.clear();
    stars.reserve(108);
    for (int i = 0; i < 108; ++i)
    {
        stars.push_back(Star{
            distX(rng),
            distY(rng) * 0.78f,
            (i % 6 == 0) ? 3.f : 2.f,
            distPhase(rng),
            distSpeed(rng),
            static_cast<std::uint8_t>(distAlpha(rng)),
            (i % 9 == 0)
        });
    }

    std::uniform_real_distribution<float> moteVX(-16.f, 8.f);
    std::uniform_real_distribution<float> moteVY(10.f, 28.f);
    std::uniform_real_distribution<float> moteRadius(1.5f, 3.2f);

    ambientMotes.clear();
    ambientMotes.reserve(64);
    for (int i = 0; i < 64; ++i)
    {
        ambientMotes.push_back(AmbientMote{
            {distX(rng), distY(rng)},
            {moteVX(rng), moteVY(rng)},
            moteRadius(rng),
            distPhase(rng),
            static_cast<std::uint8_t>(48 + (i % 5) * 18)
        });
    }
}

void LevelRenderer::reset(const Player& player)
{
    elapsedTime = 0.f;
    facingSign = 1.f;
    playerScale = {1.f, 1.f};
    playerTiltDegrees = 0.f;
    wasOnGround = player.getIsOnGround();
    wasDead = false;
    prevUpSpeed = player.getUpSpeed();
    runDustTimer = 0.f;
    emberTimer = 0.f;
    sparkleTimer = 0.f;
    blinkTimer = 0.f;
    scarfInitialized = false;
    worldParticles.clear();
}

void LevelRenderer::spawnBurst(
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
)
{
    static std::mt19937 rng(0x51A9F3);
    std::uniform_real_distribution<float> angleDist(0.f, 2.f * pi);
    std::uniform_real_distribution<float> speedDist(minSpeed, maxSpeed);
    std::uniform_real_distribution<float> lifeDist(minLife, maxLife);

    for (int i = 0; i < count; ++i)
    {
        const float a = angleDist(rng);
        const float s = speedDist(rng);
        worldParticles.push_back(Particle{
            origin,
            {std::cos(a) * s, std::sin(a) * s},
            baseColor,
            0.f,
            lifeDist(rng),
            startSize,
            0.5f,
            gravity,
            additive
        });
    }
}

void LevelRenderer::update(
    float dt,
    const Player& player,
    const std::vector<std::unique_ptr<Cube>>& cubes,
    const std::vector<std::unique_ptr<Cube>>& spikes,
    const FinishCube& finishCube,
    bool deathPending,
    bool shakeOnDeath
)
{
    (void)cubes;
    const float stepDt = std::clamp(dt, 0.f, 0.05f);
    elapsedTime += stepDt;
    blinkTimer += stepDt;
    if (blinkTimer > 3.6f)
        blinkTimer = 0.f;

    const sf::Vector3f playerPosition = player.getPosition();
    const sf::Vector2f playerSize = player.getSize();
    const float playerAngle = player.getAngle();
    const sf::Vector2f forward = forwardAxis(playerAngle);
    const float screenX = forwardPosition(playerPosition, forward);
    const float footCenterX = screenX + playerSize.x * 0.5f;
    const float footY = -playerPosition.z;
    const sf::Vector2f playerCenter{footCenterX, footY - playerSize.y * 0.5f};

    if (deathPending)
    {
        if (!wasDead && shakeOnDeath)
        {
            spawnBurst(playerCenter, 22, sf::Color(255, 96, 138), 110.f, 340.f, 0.4f, 0.85f, 7.5f, 320.f, true);
            spawnBurst(playerCenter, 10, sf::Color(255, 225, 130), 70.f, 220.f, 0.35f, 0.7f, 6.f, 180.f, true);
        }
        wasDead = true;
    }
    else
    {
        wasDead = false;

        const float forwardSpeed = player.getForwardSpeed();
        if (forwardSpeed > 1.f)
            facingSign = 1.f;
        else if (forwardSpeed < -1.f)
            facingSign = -1.f;

        const bool onGround = player.getIsOnGround();
        const float upSpeed = player.getUpSpeed();

        // Jump takeoff stretch + dust (includes coyote-time jumps)
        if (!onGround && upSpeed > 100.f && (wasOnGround || prevUpSpeed <= 100.f))
        {
            playerScale = {0.78f, 1.26f};
            spawnBurst(
                {footCenterX, footY - 2.f},
                8,
                sf::Color(186, 236, 255, 210),
                40.f,
                135.f,
                0.2f,
                0.42f,
                6.f,
                -40.f,
                false
            );
        }
        // Landing impact squash + dust
        else if (!wasOnGround && onGround)
        {
            playerScale = {1.28f, 0.74f};
            spawnBurst(
                {footCenterX - playerSize.x * 0.2f, footY - 2.f},
                5,
                sf::Color(200, 240, 255, 215),
                35.f,
                110.f,
                0.2f,
                0.38f,
                5.5f,
                -30.f,
                false
            );
            spawnBurst(
                {footCenterX + playerSize.x * 0.2f, footY - 2.f},
                5,
                sf::Color(200, 240, 255, 215),
                35.f,
                110.f,
                0.2f,
                0.38f,
                5.5f,
                -30.f,
                false
            );
        }

        // Running footstep dust
        if (onGround && std::abs(forwardSpeed) > 25.f)
        {
            runDustTimer += stepDt;
            if (runDustTimer >= 0.11f)
            {
                runDustTimer = 0.f;
                worldParticles.push_back(Particle{
                    {footCenterX - facingSign * playerSize.x * 0.28f, footY - 3.f},
                    {-facingSign * 45.f, -26.f},
                    sf::Color(182, 230, 252, 180),
                    0.f,
                    0.3f,
                    5.f,
                    0.5f,
                    -20.f,
                    false
                });
            }
        }
        else
        {
            runDustTimer = 0.08f;
        }

        wasOnGround = onGround;
        prevUpSpeed = upSpeed;

        // Smooth squash-and-stretch recovery & slight run tilt
        const float recover = 1.f - std::exp(-16.f * stepDt);
        playerScale.x += (1.f - playerScale.x) * recover;
        playerScale.y += (1.f - playerScale.y) * recover;

        const float targetTilt = (std::abs(forwardSpeed) > 10.f) ? facingSign * 5.5f : 0.f;
        playerTiltDegrees += (targetTilt - playerTiltDegrees) * (1.f - std::exp(-14.f * stepDt));

        // Update trailing scarf nodes
        const sf::Vector2f scarfAnchor{
            footCenterX - facingSign * playerSize.x * 0.22f,
            footY - playerSize.y * 0.56f * playerScale.y
        };
        if (!scarfInitialized)
        {
            scarfNodes.fill(scarfAnchor);
            scarfInitialized = true;
        }
        else
        {
            scarfNodes[0] = scarfAnchor;
            const float follow = 1.f - std::exp(-24.f * stepDt);
            for (std::size_t i = 1; i < scarfSegments; ++i)
            {
                const float wave = std::sin(elapsedTime * 7.5f + static_cast<float>(i) * 0.85f) * 3.f;
                const sf::Vector2f desired{
                    scarfNodes[i - 1].x - facingSign * 8.f,
                    scarfNodes[i - 1].y + 3.f + wave * 0.35f
                };
                scarfNodes[i].x += (desired.x - scarfNodes[i].x) * follow;
                scarfNodes[i].y += (desired.y - scarfNodes[i].y) * follow;
            }
        }
    }

    // Emit ambient lava embers
    emberTimer += stepDt;
    if (emberTimer >= 0.1f)
    {
        emberTimer = 0.f;
        static std::mt19937 emberRng(0xE3B34);
        std::uniform_real_distribution<float> dist01(0.f, 1.f);
        for (const auto& spike : spikes)
        {
            const auto slice = computeCubeSlice(*spike, playerPosition, playerAngle);
            if (!slice || slice->width < 8.f)
                continue;
            if (dist01(emberRng) < 0.45f)
            {
                worldParticles.push_back(Particle{
                    {slice->left + dist01(emberRng) * slice->width, slice->top + 2.f},
                    {(dist01(emberRng) - 0.5f) * 28.f, -38.f - dist01(emberRng) * 42.f},
                    dist01(emberRng) > 0.35f ? sf::Color(255, 174, 58) : sf::Color(255, 92, 36),
                    0.f,
                    0.55f + dist01(emberRng) * 0.4f,
                    4.f,
                    0.5f,
                    -12.f,
                    true
                });
            }
        }
    }

    // Emit golden finish sparkles
    sparkleTimer += stepDt;
    if (sparkleTimer >= 0.12f)
    {
        sparkleTimer = 0.f;
        static std::mt19937 sparkleRng(0x601D);
        std::uniform_real_distribution<float> dist01(0.f, 1.f);
        if (const auto slice = computeCubeSlice(finishCube, playerPosition, playerAngle))
        {
            if (slice->width >= 8.f)
            {
                worldParticles.push_back(Particle{
                    {
                        slice->left + dist01(sparkleRng) * slice->width,
                        slice->top + dist01(sparkleRng) * slice->height
                    },
                    {(dist01(sparkleRng) - 0.5f) * 20.f, -24.f - dist01(sparkleRng) * 34.f},
                    dist01(sparkleRng) > 0.4f ? sf::Color(255, 240, 148) : sf::Color(255, 198, 66),
                    0.f,
                    0.7f + dist01(sparkleRng) * 0.45f,
                    4.5f,
                    0.5f,
                    0.f,
                    true
                });
            }
        }
    }

    // Update ambient dust motes
    for (auto& mote : ambientMotes)
    {
        mote.position += mote.velocity * stepDt;
        if (mote.position.x < 0.f)
            mote.position.x += Display::virtualResolution.x;
        else if (mote.position.x > Display::virtualResolution.x)
            mote.position.x -= Display::virtualResolution.x;
        if (mote.position.y < 0.f)
            mote.position.y += Display::virtualResolution.y;
        else if (mote.position.y > Display::virtualResolution.y)
            mote.position.y -= Display::virtualResolution.y;
    }

    // Update world particles
    for (auto& p : worldParticles)
    {
        p.age += stepDt;
        p.velocity.y += p.gravity * stepDt;
        p.position += p.velocity * stepDt;
    }
    worldParticles.erase(
        std::remove_if(worldParticles.begin(), worldParticles.end(), [](const Particle& p) {
            return p.age >= p.lifetime;
        }),
        worldParticles.end()
    );
}

void LevelRenderer::drawGlow(
    sf::RenderTarget& target,
    sf::Vector2f center,
    float radius,
    sf::Color color
) const
{
    sf::Sprite glow(glowTexture);
    glow.setOrigin({64.f, 64.f});
    glow.setPosition(center);
    const float scale = radius / 64.f;
    glow.setScale({scale, scale});
    glow.setColor(color);

    sf::RenderStates states;
    states.blendMode = sf::BlendAdd;
    target.draw(glow, states);
}

void LevelRenderer::renderParallaxBackground(
    sf::RenderTarget& target,
    const sf::View& worldView
) const
{
    const sf::View previousView = target.getView();
    const sf::Vector2f viewCenter = worldView.getCenter();
    const sf::Vector2f viewSize = Display::virtualResolution;

    sf::View bgView = worldView;
    bgView.setCenter(Display::virtualCenter);
    bgView.setSize(viewSize);
    target.setView(bgView);

    // 1. Twilight gradient sky
    sf::VertexArray sky(sf::PrimitiveType::Triangles);
    const float W = viewSize.x;
    const float H = viewSize.y;
    const float midY = H * 0.56f;
    const sf::Color skyTop(6, 12, 26);
    const sf::Color skyMid(13, 27, 52);
    const sf::Color skyLow(22, 46, 82);

    sky.append(sf::Vertex{{0.f, 0.f}, skyTop, {}});
    sky.append(sf::Vertex{{W, 0.f}, skyTop, {}});
    sky.append(sf::Vertex{{W, midY}, skyMid, {}});
    sky.append(sf::Vertex{{0.f, 0.f}, skyTop, {}});
    sky.append(sf::Vertex{{W, midY}, skyMid, {}});
    sky.append(sf::Vertex{{0.f, midY}, skyMid, {}});

    sky.append(sf::Vertex{{0.f, midY}, skyMid, {}});
    sky.append(sf::Vertex{{W, midY}, skyMid, {}});
    sky.append(sf::Vertex{{W, H}, skyLow, {}});
    sky.append(sf::Vertex{{0.f, midY}, skyMid, {}});
    sky.append(sf::Vertex{{W, H}, skyLow, {}});
    sky.append(sf::Vertex{{0.f, H}, skyLow, {}});
    target.draw(sky);

    // 2. Twinkling stars
    sf::VertexArray starVerts(sf::PrimitiveType::Triangles);
    for (const auto& s : stars)
    {
        float sx = std::fmod(s.x - viewCenter.x * 0.04f, W);
        if (sx < 0.f)
            sx += W;
        float sy = std::fmod(s.y - viewCenter.y * 0.03f, H * 0.8f);
        if (sy < 0.f)
            sy += H * 0.8f;

        const float pulse = 0.55f + 0.45f * std::sin(elapsedTime * s.speed + s.phase);
        const std::uint8_t alpha = static_cast<std::uint8_t>(static_cast<float>(s.baseAlpha) * pulse);
        const sf::Color sc(180, 228, 255, alpha);
        appendQuad(starVerts, sx - s.size * 0.5f, sy - s.size * 0.5f, s.size, s.size, sc);
        if (s.crossFlare)
        {
            const sf::Color flareColor(140, 215, 255, static_cast<std::uint8_t>(alpha * 0.45f));
            appendQuad(starVerts, sx - s.size * 1.6f, sy - 0.5f, s.size * 3.2f, 1.f, flareColor);
            appendQuad(starVerts, sx - 0.5f, sy - s.size * 1.6f, 1.f, s.size * 3.2f, flareColor);
        }
    }
    target.draw(starVerts);

    // 3. Parallax distant mountain ridges (clean continuous silhouettes, no floating shadow blocks)
    auto drawMountainRidge = [&](float parallaxX, float parallaxY, float span, float baseY,
                                 float amplitude, sf::Color fill, sf::Color rim, std::uint32_t seed)
    {
        sf::VertexArray ridge(sf::PrimitiveType::Triangles);
        const float scrollX = viewCenter.x * parallaxX;
        const float scrollY = std::clamp(viewCenter.y * parallaxY, -90.f, 90.f);
        const int first = static_cast<int>(std::floor(scrollX / span)) - 1;
        const int last = static_cast<int>(std::ceil((scrollX + W) / span)) + 1;

        auto ridgeY = [&](int idx) -> float
        {
            const std::uint32_t h = hash2D(idx, 19, seed);
            const float n = static_cast<float>(h % 1000u) / 1000.f;
            return baseY + (0.5f - n) * amplitude - scrollY;
        };

        for (int idx = first; idx < last; ++idx)
        {
            const float x0 = static_cast<float>(idx) * span - scrollX;
            const float x1 = static_cast<float>(idx + 1) * span - scrollX;
            const float y0 = ridgeY(idx);
            const float y1 = ridgeY(idx + 1);
            const float bottomY = H + 80.f;

            ridge.append(sf::Vertex{{x0, y0}, fill, {}});
            ridge.append(sf::Vertex{{x1, y1}, fill, {}});
            ridge.append(sf::Vertex{{x1, bottomY}, fill, {}});

            ridge.append(sf::Vertex{{x0, y0}, fill, {}});
            ridge.append(sf::Vertex{{x1, bottomY}, fill, {}});
            ridge.append(sf::Vertex{{x0, bottomY}, fill, {}});

            // Subtle 2px ridge highlight
            ridge.append(sf::Vertex{{x0, y0}, rim, {}});
            ridge.append(sf::Vertex{{x1, y1}, rim, {}});
            ridge.append(sf::Vertex{{x1, y1 + 2.f}, rim, {}});

            ridge.append(sf::Vertex{{x0, y0}, rim, {}});
            ridge.append(sf::Vertex{{x1, y1 + 2.f}, rim, {}});
            ridge.append(sf::Vertex{{x0, y0 + 2.f}, rim, {}});
        }
        target.draw(ridge);
    };

    drawMountainRidge(0.08f, 0.03f, 220.f, H * 0.62f, 150.f, sf::Color(15, 31, 60), sf::Color(48, 92, 144, 90), 101u);
    drawMountainRidge(0.18f, 0.06f, 175.f, H * 0.74f, 130.f, sf::Color(12, 24, 48), sf::Color(56, 108, 162, 105), 202u);
    drawMountainRidge(0.32f, 0.09f, 140.f, H * 0.85f, 95.f, sf::Color(9, 19, 39), sf::Color(68, 134, 188, 115), 303u);

    // 4. Drifting atmospheric motes
    sf::VertexArray moteVerts(sf::PrimitiveType::Triangles);
    for (const auto& m : ambientMotes)
    {
        float mx = std::fmod(m.position.x - viewCenter.x * 0.18f + std::sin(elapsedTime * 1.4f + m.phase) * 10.f, W);
        if (mx < 0.f)
            mx += W;
        float my = std::fmod(m.position.y - viewCenter.y * 0.15f, H);
        if (my < 0.f)
            my += H;
        appendQuad(
            moteVerts,
            mx - m.radius * 0.5f,
            my - m.radius * 0.5f,
            m.radius,
            m.radius,
            sf::Color(186, 234, 255, m.alpha)
        );
    }
    target.draw(moteVerts);

    target.setView(previousView);
}

void LevelRenderer::renderMovingRail(
    sf::RenderTarget& target,
    const MovingCube& movingCube,
    sf::Vector3f playerPosition,
    float playerAngle
) const
{
    if (!computeCubeSlice(movingCube, playerPosition, playerAngle).has_value())
        return;

    const sf::Vector2f forward = forwardAxis(playerAngle);
    const sf::Vector3f halfSize = movingCube.getSize() * 0.5f;
    const sf::Vector3f startCenter = movingCube.getStartPosition() + halfSize;
    const sf::Vector3f endCenter = movingCube.getStartPosition() + movingCube.getTravel() + halfSize;

    const sf::Vector2f p0{forwardPosition(startCenter, forward), -startCenter.z};
    const sf::Vector2f p1{forwardPosition(endCenter, forward), -endCenter.z};
    const sf::Vector2f delta = p1 - p0;
    const float length = std::hypot(delta.x, delta.y);
    if (length < 8.f)
        return;

    const sf::Vector2f dir = delta / length;
    const sf::Vector2f perp{-dir.y, dir.x};
    sf::VertexArray rail(sf::PrimitiveType::Triangles);
    const sf::Color dashColor(76, 201, 240, 90);

    constexpr float dashLen = 12.f;
    constexpr float gapLen = 10.f;
    for (float d = 0.f; d < length; d += dashLen + gapLen)
    {
        const float dEnd = std::min(d + dashLen, length);
        const sf::Vector2f a = p0 + dir * d;
        const sf::Vector2f b = p0 + dir * dEnd;
        const sf::Vector2f off = perp * 1.5f;

        rail.append(sf::Vertex{a - off, dashColor, {}});
        rail.append(sf::Vertex{b - off, dashColor, {}});
        rail.append(sf::Vertex{b + off, dashColor, {}});
        rail.append(sf::Vertex{a - off, dashColor, {}});
        rail.append(sf::Vertex{b + off, dashColor, {}});
        rail.append(sf::Vertex{a + off, dashColor, {}});
    }

    appendQuad(rail, p0.x - 4.f, p0.y - 4.f, 8.f, 8.f, sf::Color(76, 201, 240, 130));
    appendQuad(rail, p1.x - 4.f, p1.y - 4.f, 8.f, 8.f, sf::Color(76, 201, 240, 130));
    target.draw(rail);
}

void LevelRenderer::renderObstacleUnion(
    sf::RenderTarget& target,
    const std::vector<SliceBounds>& slices
) const
{
    const RectilinearUnion grid = buildRectilinearUnion(slices);
    if (grid.nx == 0 || grid.ny == 0)
        return;

    // 1. Unified world-anchored stone masonry body (no seams across stacked/adjacent blocks)
    sf::VertexArray body(sf::PrimitiveType::Triangles);
    for (std::size_t iy = 0; iy < grid.ny; ++iy)
    {
        const float y0 = grid.ys[iy];
        const float y1 = grid.ys[iy + 1];
        std::size_t ix = 0;
        while (ix < grid.nx)
        {
            if (!grid.isSolid(static_cast<int>(ix), static_cast<int>(iy)))
            {
                ++ix;
                continue;
            }
            const std::size_t runStart = ix;
            while (ix < grid.nx && grid.isSolid(static_cast<int>(ix), static_cast<int>(iy)))
                ++ix;
            const float x0 = grid.xs[runStart];
            const float x1 = grid.xs[ix];
            appendQuad(body, x0, y0, x1 - x0, y1 - y0, sf::Color::White, x0, y0, x1, y1);
        }
    }
    sf::RenderStates stoneStates;
    stoneStates.texture = &stoneTexture;
    target.draw(body, stoneStates);

    // 2. Walkable icy-slate top cap ONLY on surfaces exposed to air above
    sf::VertexArray trim(sf::PrimitiveType::Triangles);
    for (std::size_t iy = 0; iy < grid.ny; ++iy)
    {
        const float y0 = grid.ys[iy];
        for (std::size_t ix = 0; ix < grid.nx; ++ix)
        {
            if (!grid.isSolid(static_cast<int>(ix), static_cast<int>(iy))
                || grid.isSolid(static_cast<int>(ix), static_cast<int>(iy) - 1))
            {
                continue;
            }

            std::size_t depthIdx = iy;
            while (depthIdx < grid.ny && grid.isSolid(static_cast<int>(ix), static_cast<int>(depthIdx)))
                ++depthIdx;
            const float solidDepth = grid.ys[depthIdx] - y0;
            const float capH = std::min(11.f, solidDepth);
            if (capH < 4.f)
                continue;

            const float x0 = grid.xs[ix];
            const float x1 = grid.xs[ix + 1];
            const float w = x1 - x0;

            appendQuad(trim, x0, y0, w, capH, sf::Color(70, 114, 158));
            appendQuad(trim, x0, y0, w, std::min(4.f, capH * 0.5f), sf::Color(156, 224, 250));
            appendQuad(trim, x0, y0 + capH - 2.f, w, 2.f, sf::Color(22, 38, 64));

            // Pixelated overhang notches locked to world X
            if (solidDepth > capH + 4.f)
            {
                constexpr float notchStep = 16.f;
                const float startX = std::floor(x0 / notchStep) * notchStep;
                for (float nx = startX; nx < x1; nx += notchStep)
                {
                    const std::uint32_t h = hash2D(static_cast<int>(nx / notchStep), static_cast<int>(std::floor(y0 / 16.f)), 404u);
                    if ((h % 3u) != 0u)
                        continue;
                    const float clippedLeft = std::max(nx, x0);
                    const float clippedRight = std::min(nx + 8.f, x1);
                    if (clippedRight > clippedLeft)
                        appendQuad(trim, clippedLeft, y0 + capH, clippedRight - clippedLeft, 4.f, sf::Color(52, 88, 128));
                }
            }
        }
    }

    // 3. Outer perimeter outline ONLY (never across internal seams)
    appendUnionPerimeterOutline(trim, grid, 2.f, sf::Color(6, 11, 20));
    target.draw(trim);
}

void LevelRenderer::renderMovingSlice(
    sf::RenderTarget& target,
    const MovingCube& movingCube,
    const SliceBounds& bounds,
    float playerAngle
) const
{
    const sf::Vector2f center{bounds.left + bounds.width * 0.5f, bounds.top + bounds.height * 0.5f};
    const bool boosted = movingCube.getSpeedMultiplier() > 1.f;
    const float pulse = 0.65f + 0.35f * std::sin(elapsedTime * (boosted ? 12.f : 4.5f));

    drawGlow(
        target,
        center,
        std::max(bounds.width, bounds.height) * 0.9f + 24.f,
        sf::Color(76, 201, 240, static_cast<std::uint8_t>((boosted ? 76.f : 48.f) * pulse))
    );

    // Pin texture coordinates to the moving cube's own position so texture rides with it
    const sf::Vector2f forward = forwardAxis(playerAngle);
    const sf::Vector3f cubePos = movingCube.getPosition();
    const float uOrigin = bounds.left - forwardPosition(cubePos, forward);
    const float vOrigin = bounds.top + cubePos.z;

    sf::VertexArray body(sf::PrimitiveType::Triangles);
    appendQuad(
        body,
        bounds.left,
        bounds.top,
        bounds.width,
        bounds.height,
        sf::Color::White,
        uOrigin,
        vOrigin,
        uOrigin + bounds.width,
        vOrigin + bounds.height
    );
    sf::RenderStates movingStates;
    movingStates.texture = &movingTexture;
    target.draw(body, movingStates);

    sf::VertexArray trim(sf::PrimitiveType::Triangles);
    const float railH = std::min(7.f, bounds.height * 0.25f);
    appendQuad(trim, bounds.left, bounds.top, bounds.width, railH, sf::Color(76, 201, 240));
    appendQuad(trim, bounds.left, bounds.top, bounds.width, 2.f, sf::Color(196, 246, 255));
    appendQuad(trim, bounds.left, bounds.top + bounds.height - railH * 0.7f, bounds.width, railH * 0.7f, sf::Color(44, 140, 182));

    if (bounds.width >= 16.f)
    {
        const float bracketW = std::min(6.f, bounds.width * 0.14f);
        appendQuad(trim, bounds.left, bounds.top, bracketW, bounds.height, sf::Color(42, 82, 116));
        appendQuad(trim, bounds.left + bounds.width - bracketW, bounds.top, bracketW, bounds.height, sf::Color(42, 82, 116));
    }

    if (bounds.width >= 14.f && bounds.height >= 20.f)
    {
        const float barW = std::min(bounds.width - 14.f, 44.f);
        const sf::Color coreColor(
            135,
            240,
            255,
            static_cast<std::uint8_t>(165.f + 90.f * pulse)
        );
        appendQuad(trim, center.x - barW * 0.5f, center.y - 2.5f, barW, 5.f, coreColor);
    }

    appendOutline(trim, bounds, 2.f, sf::Color(7, 17, 29));
    target.draw(trim);
}

void LevelRenderer::renderMagmaUnion(
    sf::RenderTarget& target,
    const std::vector<SliceBounds>& slices
) const
{
    const RectilinearUnion grid = buildRectilinearUnion(slices);
    if (grid.nx == 0 || grid.ny == 0)
        return;

    const float uShift = elapsedTime * 10.f;
    const float vShift = elapsedTime * 24.f;
    sf::VertexArray body(sf::PrimitiveType::Triangles);
    for (std::size_t iy = 0; iy < grid.ny; ++iy)
    {
        const float y0 = grid.ys[iy];
        const float y1 = grid.ys[iy + 1];
        std::size_t ix = 0;
        while (ix < grid.nx)
        {
            if (!grid.isSolid(static_cast<int>(ix), static_cast<int>(iy)))
            {
                ++ix;
                continue;
            }
            const std::size_t runStart = ix;
            while (ix < grid.nx && grid.isSolid(static_cast<int>(ix), static_cast<int>(iy)))
                ++ix;
            const float x0 = grid.xs[runStart];
            const float x1 = grid.xs[ix];
            appendQuad(
                body,
                x0,
                y0,
                x1 - x0,
                y1 - y0,
                sf::Color::White,
                x0 + uShift,
                y0 + vShift,
                x1 + uShift,
                y1 + vShift
            );
        }
    }
    sf::RenderStates magmaStates;
    magmaStates.texture = &magmaTexture;
    target.draw(body, magmaStates);

    sf::VertexArray crest(sf::PrimitiveType::Triangles);
    for (std::size_t iy = 0; iy < grid.ny; ++iy)
    {
        const float y0 = grid.ys[iy];
        for (std::size_t ix = 0; ix < grid.nx; ++ix)
        {
            if (!grid.isSolid(static_cast<int>(ix), static_cast<int>(iy))
                || grid.isSolid(static_cast<int>(ix), static_cast<int>(iy) - 1))
            {
                continue;
            }

            std::size_t depthIdx = iy;
            while (depthIdx < grid.ny && grid.isSolid(static_cast<int>(ix), static_cast<int>(depthIdx)))
                ++depthIdx;
            const float solidDepth = grid.ys[depthIdx] - y0;
            const float x0 = grid.xs[ix];
            const float x1 = grid.xs[ix + 1];
            const float w = x1 - x0;

            const float rimH = std::min(6.f, solidDepth * 0.25f);
            appendQuad(crest, x0, y0, w, rimH, sf::Color(255, 162, 52));
            appendQuad(crest, x0, y0, w, 2.f, sf::Color(255, 232, 134));

            constexpr float waveStep = 14.f;
            const float waveStart = std::floor(x0 / waveStep) * waveStep;
            for (float x = waveStart; x < x1; x += waveStep)
            {
                const float segLeft = std::max(x, x0);
                const float segRight = std::min(x + waveStep, x1);
                if (segRight - segLeft < 3.f)
                    continue;

                const float peakH = 3.5f + 4.5f * (0.5f + 0.5f * std::sin(elapsedTime * 6.5f + segLeft * 0.14f));
                const sf::Color baseC(255, 114, 34);
                const sf::Color tipC(255, 230, 128);

                crest.append(sf::Vertex{{segLeft, y0}, baseC, {}});
                crest.append(sf::Vertex{{segRight, y0}, baseC, {}});
                crest.append(sf::Vertex{{(segLeft + segRight) * 0.5f, y0 - peakH}, tipC, {}});
            }
        }
    }

    appendUnionPerimeterOutline(crest, grid, 2.f, sf::Color(46, 8, 12));
    target.draw(crest);
}

void LevelRenderer::renderFinishSlice(
    sf::RenderTarget& target,
    const SliceBounds& bounds
) const
{
    const sf::Vector2f center{bounds.left + bounds.width * 0.5f, bounds.top + bounds.height * 0.5f};
    const float pulse = 0.72f + 0.28f * std::sin(elapsedTime * 3.8f);

    drawGlow(
        target,
        center,
        std::max(bounds.width, bounds.height) * 1.15f + 56.f,
        sf::Color(255, 206, 68, static_cast<std::uint8_t>(105.f * pulse))
    );

    // 1. Gilded temple base tile
    sf::VertexArray base(sf::PrimitiveType::Triangles);
    appendQuad(
        base,
        bounds.left,
        bounds.top,
        bounds.width,
        bounds.height,
        sf::Color(255, 240, 195, 215),
        bounds.left,
        bounds.top,
        bounds.left + bounds.width,
        bounds.top + bounds.height
    );
    sf::RenderStates finishStates;
    finishStates.texture = &finishTexture;
    target.draw(base, finishStates);

    // 2. Additive vertical light beacon gradient
    sf::VertexArray beam(sf::PrimitiveType::Triangles);
    const sf::Color beamTop(255, 248, 196, 45);
    const sf::Color beamBottom(255, 212, 82, 145);
    const float left = bounds.left;
    const float right = bounds.left + bounds.width;
    const float top = bounds.top;
    const float bottom = bounds.top + bounds.height;

    beam.append(sf::Vertex{{left, top}, beamTop, {}});
    beam.append(sf::Vertex{{right, top}, beamTop, {}});
    beam.append(sf::Vertex{{right, bottom}, beamBottom, {}});
    beam.append(sf::Vertex{{left, top}, beamTop, {}});
    beam.append(sf::Vertex{{right, bottom}, beamBottom, {}});
    beam.append(sf::Vertex{{left, bottom}, beamBottom, {}});

    sf::RenderStates addStates;
    addStates.blendMode = sf::BlendAdd;
    target.draw(beam, addStates);

    // 3. Ornate golden frame + floating crystal diamond
    sf::VertexArray frame(sf::PrimitiveType::Triangles);
    appendOutline(frame, bounds, 3.f, sf::Color(255, 212, 82));
    appendQuad(frame, bounds.left, bounds.top, bounds.width, 2.f, sf::Color(255, 248, 200));

    if (bounds.width >= 14.f && bounds.height >= 24.f)
    {
        const float bob = std::sin(elapsedTime * 3.2f) * 6.f;
        const float rx = std::min(bounds.width * 0.28f, 22.f);
        const float ry = std::min(bounds.height * 0.22f, 28.f);
        const sf::Vector2f c{center.x, center.y + bob};
        const sf::Color outerGold(255, 204, 64);
        const sf::Color innerGold(255, 248, 196);

        frame.append(sf::Vertex{{c.x, c.y - ry}, innerGold, {}});
        frame.append(sf::Vertex{{c.x + rx, c.y}, outerGold, {}});
        frame.append(sf::Vertex{{c.x, c.y + ry}, outerGold, {}});
        frame.append(sf::Vertex{{c.x, c.y - ry}, innerGold, {}});
        frame.append(sf::Vertex{{c.x, c.y + ry}, outerGold, {}});
        frame.append(sf::Vertex{{c.x - rx, c.y}, outerGold, {}});

        const float irx = rx * 0.48f;
        const float iry = ry * 0.48f;
        frame.append(sf::Vertex{{c.x, c.y - iry}, sf::Color::White, {}});
        frame.append(sf::Vertex{{c.x + irx, c.y}, innerGold, {}});
        frame.append(sf::Vertex{{c.x, c.y + iry}, innerGold, {}});
        frame.append(sf::Vertex{{c.x, c.y - iry}, sf::Color::White, {}});
        frame.append(sf::Vertex{{c.x, c.y + iry}, innerGold, {}});
        frame.append(sf::Vertex{{c.x - irx, c.y}, innerGold, {}});
    }

    target.draw(frame);
}

void LevelRenderer::renderPlayer(
    sf::RenderTarget& target,
    const Player& player
) const
{
    const sf::Vector3f pPos = player.getPosition();
    const sf::Vector2f pSize = player.getSize();
    const sf::Vector2f forward = forwardAxis(player.getAngle());
    const float baseLeft = forwardPosition(pPos, forward);
    const float baseBottom = -pPos.z;

    const float drawW = pSize.x * playerScale.x;
    const float drawH = pSize.y * playerScale.y;
    const float left = baseLeft + (pSize.x - drawW) * 0.5f;
    const float top = baseBottom - drawH;
    const sf::Vector2f center{left + drawW * 0.5f, top + drawH * 0.5f};

    // 1. Soft player aura
    drawGlow(
        target,
        center,
        std::max(drawW, drawH) * 1.15f + 16.f,
        sf::Color(255, 110, 165, 68)
    );

    // 2. Flowing Celeste-style scarf trail
    if (scarfInitialized)
    {
        for (std::size_t i = scarfSegments; i > 0; --i)
        {
            const std::size_t idx = i - 1;
            const float t = static_cast<float>(idx) / static_cast<float>(scarfSegments - 1);
            const float radius = 8.5f * (1.f - 0.52f * t);
            sf::CircleShape node(radius);
            node.setOrigin({radius, radius});
            node.setPosition(scarfNodes[idx]);
            node.setFillColor(lerpColor(sf::Color(255, 120, 162), sf::Color(214, 42, 92), t));
            node.setOutlineColor(sf::Color(24, 10, 28));
            node.setOutlineThickness(1.5f);
            target.draw(node);
        }
    }

    // 3. Character body drawn with local transform for subtle run tilt
    sf::VertexArray body(sf::PrimitiveType::Triangles);
    const float localLeft = -drawW * 0.5f;
    const float localTop = -drawH;
    const SliceBounds localBounds{localLeft, localTop, drawW, drawH};

    // Crisp pearl-ice upper hood/body + cool azure cloak hem
    appendQuad(body, localLeft, localTop, drawW, drawH * 0.58f, sf::Color(238, 247, 255));
    appendQuad(body, localLeft, localTop + drawH * 0.58f, drawW, drawH * 0.42f, sf::Color(76, 182, 228));
    appendQuad(body, localLeft + 2.f, localTop + 2.f, drawW - 4.f, 4.f, sf::Color::White);

    // Coral scarf collar across chest
    appendQuad(body, localLeft + 2.f, localTop + drawH * 0.54f, drawW - 4.f, std::max(6.f, drawH * 0.11f), sf::Color(255, 86, 134));

    // Visor & expressive eyes
    const float visorH = std::max(14.f, drawH * 0.28f);
    const float visorY = localTop + drawH * 0.18f;
    const float visorW = drawW * 0.72f;
    const float visorX = -visorW * 0.5f + facingSign * drawW * 0.06f;
    appendQuad(body, visorX, visorY, visorW, visorH, sf::Color(15, 22, 42));

    const bool blinking = (blinkTimer > 3.48f);
    const float eyeW = std::max(4.f, drawW * 0.10f);
    const float eyeH = blinking ? 2.f : std::max(6.f, visorH * 0.52f);
    const float eyeOffsetY = std::clamp(-player.getUpSpeed() / 650.f, -1.f, 1.f) * (visorH * 0.16f);
    const float eyeY = visorY + (visorH - eyeH) * 0.5f + eyeOffsetY;
    const float eyeCenterX = visorX + visorW * 0.5f + facingSign * visorW * 0.14f;
    const float eyeGap = drawW * 0.14f;

    appendQuad(body, eyeCenterX - eyeGap - eyeW * 0.5f, eyeY, eyeW, eyeH, sf::Color(255, 252, 245));
    appendQuad(body, eyeCenterX + eyeGap - eyeW * 0.5f, eyeY, eyeW, eyeH, sf::Color(255, 252, 245));

    appendOutline(body, localBounds, 2.5f, sf::Color(12, 18, 34));

    sf::Transform transform;
    transform.translate({left + drawW * 0.5f, baseBottom});
    transform.rotate(sf::degrees(playerTiltDegrees));

    sf::RenderStates states;
    states.transform = transform;
    target.draw(body, states);

    // 4. Rotation pivot & wall-block feedback
    const float blockedTimer = player.getRotationBlockedTimer();
    if (GameSettings::showRotationFeedback && (player.isRotating() || blockedTimer > 0.f))
    {
        const float blockedRatio = std::clamp(blockedTimer / 0.35f, 0.f, 1.f);
        const sf::Color cueColor = (blockedRatio > 0.f)
            ? sf::Color(255, 108, 92, static_cast<std::uint8_t>(170.f + 85.f * blockedRatio))
            : sf::Color(112, 232, 255, 210);

        sf::VertexArray cue(sf::PrimitiveType::Triangles);
        // Span bar showing the 80-unit pivot arm length [baseLeft .. baseLeft + pSize.x]
        const float barY = top - 12.f;
        appendQuad(cue, baseLeft, barY, pSize.x, 3.f, cueColor);
        appendQuad(cue, baseLeft - 2.f, barY - 4.f, 4.f, 11.f, sf::Color::White);
        appendQuad(cue, baseLeft + pSize.x - 2.f, barY - 4.f, 4.f, 11.f, cueColor);

        if (blockedRatio > 0.f)
        {
            const float pad = 4.f + (1.f - blockedRatio) * 4.f;
            appendOutline(
                cue,
                SliceBounds{left - pad, top - pad, drawW + pad * 2.f, drawH + pad * 2.f},
                3.f,
                cueColor
            );
        }

        target.draw(cue);

        sf::CircleShape pivotDot(5.f);
        pivotDot.setOrigin({5.f, 5.f});
        pivotDot.setPosition({baseLeft, baseBottom - drawH * 0.5f});
        pivotDot.setFillColor(sf::Color::White);
        pivotDot.setOutlineColor(cueColor);
        pivotDot.setOutlineThickness(2.f);
        target.draw(pivotDot);
    }
}

void LevelRenderer::renderParticles(sf::RenderTarget& target) const
{
    sf::VertexArray normalVerts(sf::PrimitiveType::Triangles);
    sf::VertexArray additiveVerts(sf::PrimitiveType::Triangles);

    for (const auto& p : worldParticles)
    {
        const float progress = std::clamp(p.age / p.lifetime, 0.f, 1.f);
        const float size = p.startSize + (p.endSize - p.startSize) * progress;
        sf::Color c = p.color;
        c.a = static_cast<std::uint8_t>(static_cast<float>(c.a) * (1.f - progress));

        appendQuad(
            p.additive ? additiveVerts : normalVerts,
            p.position.x - size * 0.5f,
            p.position.y - size * 0.5f,
            size,
            size,
            c
        );
    }

    target.draw(normalVerts);
    sf::RenderStates addStates;
    addStates.blendMode = sf::BlendAdd;
    target.draw(additiveVerts, addStates);
}

void LevelRenderer::renderWorld(
    sf::RenderTarget& target,
    const sf::View& worldView,
    const Player& player,
    const std::vector<std::unique_ptr<Cube>>& cubes,
    const std::vector<std::unique_ptr<Cube>>& spikes,
    const FinishCube& finishCube,
    bool deathPending
) const
{
    renderParallaxBackground(target, worldView);

    const sf::Vector3f playerPosition = player.getPosition();
    const float playerAngle = player.getAngle();

    // 1. Moving cube travel rails behind slices
    for (const auto& cube : cubes)
    {
        if (const auto* movingCube = dynamic_cast<const MovingCube*>(cube.get()))
            renderMovingRail(target, *movingCube, playerPosition, playerAngle);
    }

    // 2. Unified terrain slices + individual moving platforms
    std::vector<SliceBounds> obstacleSlices;
    obstacleSlices.reserve(cubes.size());
    for (const auto& cube : cubes)
    {
        const auto slice = computeCubeSlice(*cube, playerPosition, playerAngle);
        if (!slice)
            continue;

        if (const auto* movingCube = dynamic_cast<const MovingCube*>(cube.get()))
            renderMovingSlice(target, *movingCube, *slice, playerAngle);
        else
            obstacleSlices.push_back(*slice);
    }
    renderObstacleUnion(target, obstacleSlices);

    // 3. Unified molten magma hazards
    std::vector<SliceBounds> magmaSlices;
    magmaSlices.reserve(spikes.size());
    for (const auto& spike : spikes)
    {
        if (const auto slice = computeCubeSlice(*spike, playerPosition, playerAngle))
            magmaSlices.push_back(*slice);
    }
    renderMagmaUnion(target, magmaSlices);

    // 4. Golden finish shrine
    if (const auto finishSlice = computeCubeSlice(finishCube, playerPosition, playerAngle))
        renderFinishSlice(target, *finishSlice);

    // 5. Player & world particles
    if (!deathPending)
        renderPlayer(target, player);
    renderParticles(target);
}

void LevelRenderer::renderScreenOverlay(
    sf::RenderTarget& target,
    sf::Vector2f shakeOffset
) const
{
    (void)target;
    (void)shakeOffset;
}
