#include "states/LevelState.hpp"

#include "GameSettings.hpp"
#include "game/ObstacleCube.hpp"
#include "game/MovingCube.hpp"
#include "game/SpikeCube.hpp"
#include "UIStyle.hpp"
#include "UITheme.hpp"
#include "LevelProgress.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>

constexpr float edgeMargin = 100.f; // pixels from the window edge before the world starts scrolling
constexpr float cameraMoveSpeed = 500.f;
constexpr float cameraFollowResponsiveness = 12.f;
constexpr float platformSpeedUpMultiplier = 3.f;

namespace
{
    std::string formatTime(float seconds)
    {
        const int minutes = static_cast<int>(seconds) / 60;
        const int wholeSeconds = static_cast<int>(seconds) % 60;
        const int centiseconds = static_cast<int>(seconds * 100.f) % 100;

        std::ostringstream result;
        result << std::setfill('0') << std::setw(2) << minutes
               << ':' << std::setw(2) << wholeSeconds
               << '.' << std::setw(2) << centiseconds;
        return result.str();
    }

    std::string formatAngle(float radians)
    {
        constexpr float pi = 3.14159265358979323846f;
        float degrees = std::fmod(radians * 180.f / pi, 360.f);
        if (degrees < 0.f)
            degrees += 360.f;

        std::ostringstream result;
        result << std::fixed << std::setprecision(1) << degrees;
        return result.str();
    }

    sf::ConvexShape makeAngleIndicator()
    {
        sf::ConvexShape result(7);
        result.setPoint(0, {0.f, 1.5f});
        result.setPoint(1, {21.f, 1.5f});
        result.setPoint(2, {21.f, 0.f});
        result.setPoint(3, {29.f, 3.5f});
        result.setPoint(4, {21.f, 7.f});
        result.setPoint(5, {21.f, 5.5f});
        result.setPoint(6, {0.f, 5.5f});
        result.setOrigin({0.f, 3.5f});
        result.setFillColor(UITheme::accentHover);
        return result;
    }

    void drawCompassReticle(sf::RenderTarget& target, sf::Vector2f center, float radius)
    {
        sf::CircleShape ring(radius);
        ring.setOrigin({radius, radius});
        ring.setPosition(center);
        ring.setFillColor(sf::Color(8, 17, 32, 220));
        ring.setOutlineColor(sf::Color(76, 201, 240, 145));
        ring.setOutlineThickness(1.5f);
        target.draw(ring);

        sf::VertexArray ticks(sf::PrimitiveType::Triangles);
        const sf::Color tickCol(76, 201, 240, 170);
        const auto addRect = [&](float x, float y, float w, float h)
        {
            ticks.append(sf::Vertex{{x, y}, tickCol, {}});
            ticks.append(sf::Vertex{{x + w, y}, tickCol, {}});
            ticks.append(sf::Vertex{{x + w, y + h}, tickCol, {}});
            ticks.append(sf::Vertex{{x, y}, tickCol, {}});
            ticks.append(sf::Vertex{{x + w, y + h}, tickCol, {}});
            ticks.append(sf::Vertex{{x, y + h}, tickCol, {}});
        };

        addRect(center.x - 1.f, center.y - radius + 2.f, 2.f, 5.f);
        addRect(center.x - 1.f, center.y + radius - 7.f, 2.f, 5.f);
        addRect(center.x - radius + 2.f, center.y - 1.f, 5.f, 2.f);
        addRect(center.x + radius - 7.f, center.y - 1.f, 5.f, 2.f);
        target.draw(ticks);

        sf::CircleShape hub(3.5f);
        hub.setOrigin({3.5f, 3.5f});
        hub.setPosition(center);
        hub.setFillColor(UITheme::text);
        target.draw(hub);
    }

    void appendRadarRect(
        sf::VertexArray& verts,
        float left,
        float top,
        float width,
        float height,
        sf::Color color
    )
    {
        if (width <= 0.f || height <= 0.f)
            return;

        const float right = left + width;
        const float bottom = top + height;
        verts.append(sf::Vertex{{left, top}, color, {}});
        verts.append(sf::Vertex{{right, top}, color, {}});
        verts.append(sf::Vertex{{right, bottom}, color, {}});
        verts.append(sf::Vertex{{left, top}, color, {}});
        verts.append(sf::Vertex{{right, bottom}, color, {}});
        verts.append(sf::Vertex{{left, bottom}, color, {}});
    }

    void appendRadarSegment(
        sf::VertexArray& verts,
        sf::Vector2f a,
        sf::Vector2f b,
        float thickness,
        sf::Color color
    )
    {
        const sf::Vector2f delta = b - a;
        const float len = std::hypot(delta.x, delta.y);
        if (len < 0.5f)
            return;
        const sf::Vector2f perp{-delta.y / len * (thickness * 0.5f), delta.x / len * (thickness * 0.5f)};
        verts.append(sf::Vertex{a - perp, color, {}});
        verts.append(sf::Vertex{b - perp, color, {}});
        verts.append(sf::Vertex{b + perp, color, {}});
        verts.append(sf::Vertex{a - perp, color, {}});
        verts.append(sf::Vertex{b + perp, color, {}});
        verts.append(sf::Vertex{a + perp, color, {}});
    }

    bool clipSegmentToRect(
        sf::Vector2f& a,
        sf::Vector2f& b,
        const sf::FloatRect& rect
    )
    {
        const float dx = b.x - a.x;
        const float dy = b.y - a.y;
        float t0 = 0.f;
        float t1 = 1.f;
        const float p[4] = {-dx, dx, -dy, dy};
        const float q[4] = {
            a.x - rect.position.x,
            rect.position.x + rect.size.x - a.x,
            a.y - rect.position.y,
            rect.position.y + rect.size.y - a.y
        };
        for (int i = 0; i < 4; ++i)
        {
            if (std::abs(p[i]) < 1e-6f)
            {
                if (q[i] < 0.f)
                    return false;
            }
            else
            {
                const float r = q[i] / p[i];
                if (p[i] < 0.f)
                {
                    if (r > t1) return false;
                    t0 = std::max(t0, r);
                }
                else
                {
                    if (r < t0) return false;
                    t1 = std::min(t1, r);
                }
            }
        }
        const sf::Vector2f origA = a;
        a = origA + sf::Vector2f{dx * t0, dy * t0};
        b = origA + sf::Vector2f{dx * t1, dy * t1};
        return true;
    }

    constexpr float restartCloseDuration = 0.18f;
    constexpr float restartHoldDuration = 0.04f;
    constexpr float deathImpactDelay = 0.42f;
    constexpr float deathCloseDuration = 0.24f;
    constexpr float deathHoldDuration = 0.08f;
    constexpr float entryOpenDuration = 0.28f;

    int lastInstructedLevelIndex = -1;

    float easeInOutCubic(float t)
    {
        t = std::clamp(t, 0.f, 1.f);
        return t < 0.5f
            ? 4.f * t * t * t
            : 1.f - std::pow(-2.f * t + 2.f, 3.f) * 0.5f;
    }

    float easeOutCubic(float t)
    {
        t = std::clamp(t, 0.f, 1.f);
        const float inv = 1.f - t;
        return 1.f - inv * inv * inv;
    }

    void drawShutterTransition(
        sf::RenderTarget& target,
        float progress,
        sf::Color edgeColor
    )
    {
        progress = std::clamp(progress, 0.f, 1.f);
        if (progress <= 0.001f)
            return;

        const float W = Display::virtualResolution.x;
        const float H = Display::virtualResolution.y;
        const sf::Color bladeColor(5, 11, 24);

        if (progress >= 0.999f)
        {
            sf::RectangleShape full(Display::virtualResolution);
            full.setFillColor(bladeColor);
            target.draw(full);
            // Subtle center energy seam
            const float slant = 140.f;
            sf::VertexArray line(sf::PrimitiveType::Triangles);
            const sf::Vector2f top{W * 0.5f + slant, 0.f};
            const sf::Vector2f bot{W * 0.5f - slant, H};
            const sf::Vector2f n{2.f, 0.f};
            const sf::Color glowCol(edgeColor.r, edgeColor.g, edgeColor.b, 150);
            line.append(sf::Vertex{top - n, glowCol, {}});
            line.append(sf::Vertex{top + n, glowCol, {}});
            line.append(sf::Vertex{bot + n, glowCol, {}});
            line.append(sf::Vertex{top - n, glowCol, {}});
            line.append(sf::Vertex{bot + n, glowCol, {}});
            line.append(sf::Vertex{bot - n, glowCol, {}});
            target.draw(line);
            return;
        }

        const float slant = 140.f;
        const float off = (1.f - progress) * (W * 0.5f + slant + 24.f);
        const float farPad = 260.f;

        const sf::Vector2f leftTop{W * 0.5f + slant - off, 0.f};
        const sf::Vector2f leftBot{W * 0.5f - slant - off, H};
        const sf::Vector2f rightTop{W * 0.5f + slant + off, 0.f};
        const sf::Vector2f rightBot{W * 0.5f - slant + off, H};

        sf::VertexArray verts(sf::PrimitiveType::Triangles);
        const auto addQuad = [&](sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Vector2f d, sf::Color col)
        {
            verts.append(sf::Vertex{a, col, {}});
            verts.append(sf::Vertex{b, col, {}});
            verts.append(sf::Vertex{c, col, {}});
            verts.append(sf::Vertex{a, col, {}});
            verts.append(sf::Vertex{c, col, {}});
            verts.append(sf::Vertex{d, col, {}});
        };

        // Solid dark navy shutter blades
        addQuad({-farPad, 0.f}, leftTop, leftBot, {-farPad, H}, bladeColor);
        addQuad(rightTop, {W + farPad, 0.f}, {W + farPad, H}, rightBot, bladeColor);

        // Glowing leading edge strips
        const sf::Color outerGlow(edgeColor.r, edgeColor.g, edgeColor.b, 85);
        const sf::Color coreGlow(edgeColor.r, edgeColor.g, edgeColor.b, 235);
        addQuad(leftTop - sf::Vector2f{16.f, 0.f}, leftTop, leftBot, leftBot - sf::Vector2f{16.f, 0.f}, outerGlow);
        addQuad(leftTop - sf::Vector2f{3.f, 0.f}, leftTop, leftBot, leftBot - sf::Vector2f{3.f, 0.f}, coreGlow);
        addQuad(rightTop, rightTop + sf::Vector2f{16.f, 0.f}, rightBot + sf::Vector2f{16.f, 0.f}, rightBot, outerGlow);
        addQuad(rightTop, rightTop + sf::Vector2f{3.f, 0.f}, rightBot + sf::Vector2f{3.f, 0.f}, rightBot, coreGlow);

        target.draw(verts);
    }

    std::vector<sf::Vector2f> clipPolygonToRect(
        const std::vector<sf::Vector2f>& input,
        const sf::FloatRect& rect
    )
    {
        const float minX = rect.position.x;
        const float maxX = rect.position.x + rect.size.x;
        const float minY = rect.position.y;
        const float maxY = rect.position.y + rect.size.y;

        auto clipEdge = [](
            const std::vector<sf::Vector2f>& poly,
            auto inside,
            auto intersect
        ) -> std::vector<sf::Vector2f>
        {
            std::vector<sf::Vector2f> out;
            if (poly.empty())
                return out;
            sf::Vector2f prev = poly.back();
            bool prevInside = inside(prev);
            for (const sf::Vector2f& curr : poly)
            {
                const bool currInside = inside(curr);
                if (currInside)
                {
                    if (!prevInside)
                        out.push_back(intersect(prev, curr));
                    out.push_back(curr);
                }
                else if (prevInside)
                {
                    out.push_back(intersect(prev, curr));
                }
                prev = curr;
                prevInside = currInside;
            }
            return out;
        };

        std::vector<sf::Vector2f> poly = input;
        poly = clipEdge(
            poly,
            [&](sf::Vector2f p) { return p.x >= minX; },
            [&](sf::Vector2f a, sf::Vector2f b) {
                const float t = (minX - a.x) / (b.x - a.x);
                return sf::Vector2f{minX, a.y + (b.y - a.y) * t};
            }
        );
        poly = clipEdge(
            poly,
            [&](sf::Vector2f p) { return p.x <= maxX; },
            [&](sf::Vector2f a, sf::Vector2f b) {
                const float t = (maxX - a.x) / (b.x - a.x);
                return sf::Vector2f{maxX, a.y + (b.y - a.y) * t};
            }
        );
        poly = clipEdge(
            poly,
            [&](sf::Vector2f p) { return p.y >= minY; },
            [&](sf::Vector2f a, sf::Vector2f b) {
                const float t = (minY - a.y) / (b.y - a.y);
                return sf::Vector2f{a.x + (b.x - a.x) * t, minY};
            }
        );
        poly = clipEdge(
            poly,
            [&](sf::Vector2f p) { return p.y <= maxY; },
            [&](sf::Vector2f a, sf::Vector2f b) {
                const float t = (maxY - a.y) / (b.y - a.y);
                return sf::Vector2f{a.x + (b.x - a.x) * t, maxY};
            }
        );
        return poly;
    }

    void renderMinimap(
        sf::RenderTarget& target,
        const Player& player,
        const std::vector<std::unique_ptr<Cube>>& cubes,
        const std::vector<std::unique_ptr<Cube>>& spikes,
        const FinishCube& finishCube,
        sf::Text& caption,
        sf::Text& modeText
    )
    {
        if (GameSettings::minimapMode == GameSettings::MinimapMode::Off)
            return;

        const bool fullMode = (GameSettings::minimapMode == GameSettings::MinimapMode::Full);
        const sf::FloatRect panelBounds{{1054.f, 24.f}, {202.f, 212.f}};
        const sf::FloatRect innerBounds{{1064.f, 52.f}, {182.f, 174.f}};
        const sf::Vector2f center{
            innerBounds.position.x + innerBounds.size.x * 0.5f,
            innerBounds.position.y + innerBounds.size.y * 0.5f
        };

        UIStyle::drawPanel(target, panelBounds);
        caption.setPosition({1068.f, 31.f});
        UIStyle::drawTextWithShadow(target, caption);

        modeText.setString(fullMode ? "FULL" : "TERRAIN");
        modeText.setFillColor(fullMode ? sf::Color(88, 218, 180) : UITheme::accent);
        const sf::FloatRect modeBounds = modeText.getLocalBounds();
        modeText.setOrigin({modeBounds.position.x + modeBounds.size.x, modeBounds.position.y});
        modeText.setPosition({1242.f, 33.f});
        UIStyle::drawTextWithShadow(target, modeText);

        sf::VertexArray bgVerts(sf::PrimitiveType::Triangles);
        appendRadarRect(
            bgVerts,
            innerBounds.position.x,
            innerBounds.position.y,
            innerBounds.size.x,
            innerBounds.size.y,
            sf::Color(6, 13, 26, 235)
        );
        // Subtle crosshair grid aligned to the player's horizontal slice plane
        appendRadarRect(bgVerts, center.x - 0.5f, innerBounds.position.y, 1.f, innerBounds.size.y, sf::Color(76, 201, 240, 28));
        appendRadarRect(bgVerts, innerBounds.position.x, center.y - 0.5f, innerBounds.size.x, 1.f, sf::Color(76, 201, 240, 28));
        target.draw(bgVerts);

        const float worldHalfSpan = fullMode ? 720.f : 520.f;
        const float scale = (innerBounds.size.x * 0.5f) / worldHalfSpan;
        const sf::Vector3f pPos = player.getPosition();
        const sf::Vector2f pSize = player.getSize();
        const float playerBottom = pPos.z;
        const float playerTop = pPos.z + pSize.y;

        // Heading-up rotation: player forward always points straight RIGHT (+X)
        // on the radar, matching the 2D slice view left/right directly.
        const float angle = player.getAngle();
        const float cosA = std::cos(angle);
        const float sinA = std::sin(angle);
        const auto toRadar = [&](float wx, float wy) -> sf::Vector2f {
            const float dx = wx - pPos.x;
            const float dy = wy - pPos.y;
            const float u = dx * cosA + dy * sinA;
            const float v = -dx * sinA + dy * cosA;
            return {
                center.x + u * scale,
                center.y - v * scale
            };
        };

        const auto drawBoxFootprint = [&](sf::VertexArray& verts, sf::VertexArray& borderVerts, const Cube& cube, sf::Color fill, sf::Color border) {
            const sf::Vector3f pos = cube.getPosition();
            const sf::Vector3f size = cube.getSize();
            const std::vector<sf::Vector2f> quad = {
                toRadar(pos.x, pos.y),
                toRadar(pos.x + size.x, pos.y),
                toRadar(pos.x + size.x, pos.y + size.y),
                toRadar(pos.x, pos.y + size.y)
            };
            const std::vector<sf::Vector2f> clipped = clipPolygonToRect(quad, innerBounds);
            if (clipped.size() < 3)
                return;

            for (std::size_t i = 1; i + 1 < clipped.size(); ++i)
            {
                verts.append(sf::Vertex{clipped[0], fill, {}});
                verts.append(sf::Vertex{clipped[i], fill, {}});
                verts.append(sf::Vertex{clipped[i + 1], fill, {}});
            }
            for (std::size_t i = 0; i < clipped.size(); ++i)
            {
                const sf::Vector2f a = clipped[i];
                const sf::Vector2f b = clipped[(i + 1) % clipped.size()];
                appendRadarSegment(borderVerts, a, b, 1.f, border);
            }
        };

        sf::VertexArray floorVerts(sf::PrimitiveType::Triangles);
        sf::VertexArray floorBorders(sf::PrimitiveType::Triangles);
        sf::VertexArray wallVerts(sf::PrimitiveType::Triangles);
        sf::VertexArray wallBorders(sf::PrimitiveType::Triangles);
        sf::VertexArray movingVerts(sf::PrimitiveType::Triangles);
        sf::VertexArray movingBorders(sf::PrimitiveType::Triangles);

        const auto drawDefaultBlock = [&](const Cube& cube) {
            const float cubeTop = cube.getPosition().z + cube.getSize().z;
            if (cubeTop <= playerBottom + 20.f)
            {
                drawBoxFootprint(
                    floorVerts,
                    floorBorders,
                    cube,
                    sf::Color(42, 78, 120, 195),
                    sf::Color(92, 152, 208, 150)
                );
            }
            else
            {
                drawBoxFootprint(
                    wallVerts,
                    wallBorders,
                    cube,
                    sf::Color(96, 178, 240, 215),
                    sf::Color(200, 240, 255, 225)
                );
            }
        };

        for (const auto& cube : cubes)
        {
            const sf::Vector3f pos = cube->getPosition();
            const sf::Vector3f size = cube->getSize();
            const float cubeBottom = pos.z;
            const float cubeTop = pos.z + size.z;

            // Hide high ceilings/roofs and far-below abyss blocks so corridors remain readable
            if (cubeBottom > playerTop + 180.f || cubeTop < playerBottom - 260.f)
                continue;

            if (const auto* moving = dynamic_cast<const MovingCube*>(cube.get()))
            {
                const sf::Vector3f half = size * 0.5f;
                sf::Vector2f t0 = toRadar(moving->getStartPosition().x + half.x, moving->getStartPosition().y + half.y);
                sf::Vector2f t1 = toRadar(
                    moving->getStartPosition().x + moving->getTravel().x + half.x,
                    moving->getStartPosition().y + moving->getTravel().y + half.y
                );
                if (clipSegmentToRect(t0, t1, innerBounds))
                    appendRadarSegment(movingVerts, t0, t1, 1.5f, sf::Color(76, 201, 240, 90));

                drawBoxFootprint(
                    movingVerts,
                    movingBorders,
                    *cube,
                    sf::Color(68, 206, 242, 185),
                    sf::Color(196, 248, 255, 220)
                );
            }
            else
            {
                drawDefaultBlock(*cube);
            }
        }

        sf::VertexArray spikeVerts(sf::PrimitiveType::Triangles);
        sf::VertexArray spikeBorders(sf::PrimitiveType::Triangles);
        for (const auto& spike : spikes)
        {
            const sf::Vector3f pos = spike->getPosition();
            const sf::Vector3f size = spike->getSize();
            if (pos.z > playerTop + 180.f || pos.z + size.z < playerBottom - 260.f)
                continue;

            if (fullMode)
            {
                drawBoxFootprint(
                    spikeVerts,
                    spikeBorders,
                    *spike,
                    sf::Color(248, 86, 62, 210),
                    sf::Color(255, 196, 120, 230)
                );
            }
            else
            {
                drawDefaultBlock(*spike);
            }
        }

        sf::VertexArray finishVerts(sf::PrimitiveType::Triangles);
        sf::VertexArray finishBorders(sf::PrimitiveType::Triangles);
        {
            const sf::Vector3f pos = finishCube.getPosition();
            const sf::Vector3f size = finishCube.getSize();
            if (pos.z <= playerTop + 180.f && pos.z + size.z >= playerBottom - 260.f)
            {
                if (fullMode)
                {
                    drawBoxFootprint(
                        finishVerts,
                        finishBorders,
                        finishCube,
                        sf::Color(255, 212, 82, 225),
                        sf::Color(255, 246, 180, 240)
                    );
                }
                else
                {
                    drawDefaultBlock(finishCube);
                }
            }
        }

        target.draw(floorVerts);
        target.draw(floorBorders);
        target.draw(wallVerts);
        target.draw(wallBorders);
        target.draw(movingVerts);
        target.draw(movingBorders);
        if (fullMode)
        {
            target.draw(spikeVerts);
            target.draw(spikeBorders);
            target.draw(finishVerts);
            target.draw(finishBorders);
        }

        // Infinite horizontal slice ray (always left-to-right matching screen)
        sf::VertexArray playerVerts(sf::PrimitiveType::Triangles);
        appendRadarSegment(
            playerVerts,
            {innerBounds.position.x, center.y},
            {innerBounds.position.x + innerBounds.size.x, center.y},
            1.5f,
            sf::Color(110, 232, 255, 145)
        );

        // Player 80-unit body segment pointing straight right along the slice plane
        const float bodyLen = std::max(4.f, pSize.x * scale);
        const sf::Vector2f bodyEnd{center.x + bodyLen, center.y};
        appendRadarSegment(playerVerts, center, bodyEnd, 3.5f, sf::Color(255, 120, 165));
        target.draw(playerVerts);

        // Optional rotation sweep circle on radar
        const float blockedTimer = player.getRotationBlockedTimer();
        if (GameSettings::showRotationFeedback && (player.isRotating() || blockedTimer > 0.f))
        {
            const bool blocked = blockedTimer > 0.f;
            sf::CircleShape sweep(bodyLen);
            sweep.setOrigin({bodyLen, bodyLen});
            sweep.setPosition(center);
            sweep.setFillColor(blocked ? sf::Color(255, 96, 84, 30) : sf::Color(76, 201, 240, 20));
            sweep.setOutlineColor(blocked ? sf::Color(255, 112, 92, 220) : sf::Color(110, 232, 255, 165));
            sweep.setOutlineThickness(1.5f);
            target.draw(sweep);
        }

        sf::CircleShape pivot(3.f);
        pivot.setOrigin({3.f, 3.f});
        pivot.setPosition(center);
        pivot.setFillColor(sf::Color::White);
        target.draw(pivot);

        // Crisp world-North (+Y) marker on the radar border for global orientation
        const sf::Vector2f northDir{sinA, -cosA};
        const float maxRx = innerBounds.size.x * 0.5f - 5.f;
        const float maxRy = innerBounds.size.y * 0.5f - 5.f;
        const float tx = std::abs(northDir.x) > 1e-4f ? maxRx / std::abs(northDir.x) : 1e6f;
        const float ty = std::abs(northDir.y) > 1e-4f ? maxRy / std::abs(northDir.y) : 1e6f;
        const sf::Vector2f northPos = center + northDir * std::min(tx, ty);
        sf::CircleShape northDot(3.f);
        northDot.setOrigin({3.f, 3.f});
        northDot.setPosition(northPos);
        northDot.setFillColor(UITheme::gold);
        northDot.setOutlineColor(sf::Color(6, 13, 26));
        northDot.setOutlineThickness(1.f);
        target.draw(northDot);

        // Crisp inner radar border
        sf::VertexArray frameVerts(sf::PrimitiveType::Triangles);
        const float l = innerBounds.position.x;
        const float t = innerBounds.position.y;
        const float w = innerBounds.size.x;
        const float h = innerBounds.size.y;
        const sf::Color frameCol(76, 201, 240, 130);
        appendRadarRect(frameVerts, l, t, w, 1.f, frameCol);
        appendRadarRect(frameVerts, l, t + h - 1.f, w, 1.f, frameCol);
        appendRadarRect(frameVerts, l, t, 1.f, h, frameCol);
        appendRadarRect(frameVerts, l + w - 1.f, t, 1.f, h, frameCol);
        target.draw(frameVerts);
    }

    sf::Vector2f forwardAxis(float angle)
    {
        return {std::cos(angle),std::sin(angle)};
    }

    float dot(sf::Vector2f first,sf::Vector2f second)
    {
        return first.x * second.x + first.y * second.y;
    }

    struct CubeSlice
    {
        float start;
        float end;
        float height;
    };

    float forwardPosition(sf::Vector3f position, sf::Vector2f forward)
    {
        return dot(forward,{position.x,position.y});
    }

    std::optional<CubeSlice> cubeSlice(
        const Cube& cube,
        sf::Vector3f playerPosition,
        float playerAngle
    )
    {
        const sf::Vector3f cubePosition = cube.getPosition();
        const sf::Vector3f cubeSize = cube.getSize();
        const sf::Vector2f forward = forwardAxis(playerAngle);
        const float origin[2] = {playerPosition.x,playerPosition.y};
        const float direction[2] = {forward.x,forward.y};
        const float minimum[2] = {cubePosition.x,cubePosition.y};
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
                std::swap(first,second);
            start = std::max(start,first);
            end = std::min(end,second);
        }

        if (start > end)
            return std::nullopt;

        return CubeSlice{
            start,
            end,
            cubeSize.z
        };
    }

}

void LevelState::clearInstructionHistory()
{
    lastInstructedLevelIndex = -1;
}

LevelState::LevelState(AssetManager& assets,std::queue<StateRequest>& stateRequests,int levelIndex):
State(assets,stateRequests),
level(),
cubes(),
spikes(),
finishCube(),
player({0,0,0},{0,0}),
levelRenderer(),
cameraPosition({0,0,0}),
cameraAngle(0),
worldView(sf::FloatRect({0.f, 0.f}, Display::virtualResolution)),
cameraInitialized(false),
levelIndex(levelIndex),
instructionsShown(levelIndex == lastInstructedLevelIndex)
,
restartRequested(false)
,
deathPending(false),
fastRestart(false),
shakeOnDeath(false),
deathElapsed(0.f),
fadeInElapsed(0.f),
cameraFollowPending(false),
cameraPanned(false),
levelTime(0.f),
earnedStars(0),
timerPanel(UITheme::makePanel({24.f, 24.f}, {200.f, 70.f})),
timerCaption(UITheme::makeText(assets, "TIME", 12, UITheme::accent)),
timerText(UITheme::makeText(assets, "00:00.00", 26, UITheme::text)),
anglePanel(UITheme::makePanel({240.f, 24.f}, {204.f, 102.f})),
angleText(UITheme::makeText(assets, "ANGLE  0.0 deg", 14, UITheme::text)),
angleIndicator(makeAngleIndicator()),
radarCaption(UITheme::makeText(assets, "RADAR", 12, UITheme::accent)),
radarModeText(UITheme::makeText(assets, "TERRAIN", 11, UITheme::accent)),
rotationBlockedText(UITheme::makeText(assets, "BLOCKED", 11, UITheme::coral))
{
    const auto levelFiles = getLevelFiles();
    if (levelIndex < 0 || levelIndex >= static_cast<int>(levelFiles.size()))
        throw std::out_of_range("Selected level does not exist");

    level = loadLevel(levelFiles[levelIndex]);
    player = Player(level.playerPosition,level.playerSize);
    finishCube = std::make_unique<FinishCube>(level.finish.position,level.finish.size);

    for (const auto& cube:level.cubes)
    {
        cubes.push_back(
            std::make_unique<ObstacleCube>(cube.position,cube.size)
        );
    }
    for (const auto& cube:level.movingCubes)
    {
        cubes.push_back(
            std::make_unique<MovingCube>(
                cube.position,cube.size,cube.travel,cube.speed
            )
        );
    }
    for (const auto& spike:level.spikes)
        spikes.push_back(std::make_unique<SpikeCube>(spike.position,spike.size));

    levelRenderer.reset(player);
    assets.playMusic("assets/sounds/bgm_level.wav", 50.f, 1.f);
}

LevelState::~LevelState()
{
    assets.stopAllLoopingSounds();
}

void LevelState::processEvent(const std::optional<sf::Event>& event, sf::RenderWindow& window)
{
    player.processEvent(event,window);
    if (const auto* keyPressed = event->getIf<sf::Event::KeyPressed>())
    {
        if (level.allowRestart
            && GameSettings::matchesAction(GameSettings::KeyAction::Restart, *keyPressed))
        {
            assets.stopAllLoopingSounds();
            assets.playSound("assets/sounds/restart.wav", 85.f);
            deathPending = true;
            fastRestart = true;
            shakeOnDeath = false;
            deathElapsed = 0.f;
            restartRequested = true;
            return;
        }
        if (keyPressed->scancode == sf::Keyboard::Scan::Escape)
        {
            assets.stopAllLoopingSounds();
            assets.playSound("assets/sounds/ui_back.wav", 82.f);
            stateRequests.push(
                StateRequest(StateRequest::Type::Push,StateID::Pause)
            );
        }
    }
}

void LevelState::update(float dt,sf::RenderWindow& window)
{
    if (deathPending)
    {
        assets.setMusicDucking(0.18f);
        levelRenderer.update(dt, player, cubes, spikes, *finishCube, true, shakeOnDeath);
        const float totalDuration = fastRestart
            ? (restartCloseDuration + restartHoldDuration)
            : (deathImpactDelay + deathCloseDuration + deathHoldDuration);
        deathElapsed += std::max(dt, 0.f);
        if (deathElapsed >= totalDuration)
        {
            stateRequests.push(StateRequest(StateRequest::Type::Pop,StateID::Null));
            stateRequests.push(StateRequest(StateRequest::Type::Push,StateID::Level,levelIndex));
            restartRequested = true;
            return;
        }
        return;
    }

    assets.playMusic("assets/sounds/bgm_level.wav", 50.f, 1.f);

    fadeInElapsed += std::max(dt, 0.f);
    if (instructionsShown)
        levelTime += std::max(dt, 0.f);

    const sf::Vector3f previousPlayerPosition = player.getPosition();

    // Synchronize moving cubes and player physics across sub-steps so rising
    // or sliding platforms carry the player without embedding them.
    const bool speedUpPlatforms =
        GameSettings::isActionPressed(GameSettings::KeyAction::SpeedUpPlatforms);
    const float speedMultiplier = speedUpPlatforms ? platformSpeedUpMultiplier : 1.f;
    for (const auto& cube:cubes)
    {
        if (auto* movingCube = dynamic_cast<MovingCube*>(cube.get()))
            movingCube->setSpeedMultiplier(speedMultiplier);
    }

    const float physicsDt = std::min(std::max(dt, 0.f), Player::maxFrameTime);
    if (physicsDt > 0.f)
    {
        player.applyControls(physicsDt, cubes, level.allowJump, level.allowRotate);

        const int steps = std::max(
            1,
            static_cast<int>(std::ceil((physicsDt * speedMultiplier) / Player::maxSubStepTime))
        );
        const float stepDt = physicsDt / static_cast<float>(steps);

        std::vector<Player::MovingCubeStep> movingSteps;
        movingSteps.reserve(cubes.size());
        for (int step = 0; step < steps; ++step)
        {
            movingSteps.clear();
            for (const auto& cube:cubes)
            {
                if (auto* movingCube = dynamic_cast<MovingCube*>(cube.get()))
                    movingSteps.push_back(player.captureMovingCubeStep(*movingCube));
            }

            for (const auto& cube:cubes)
                cube->update(stepDt);
            for (const auto& spike:spikes)
                spike->update(stepDt);

            player.resolveMovingCubes(movingSteps, cubes);
            player.stepPhysics(stepDt, cubes);
        }
    }

    for (const auto& spike:spikes)
    {
        if (player.hurtboxCollidesWith(*spike))
        {
            assets.setMusicDucking(0.18f);
            assets.playSound("assets/sounds/death_spike.wav", 90.f);
            deathPending = true;
            shakeOnDeath = true;
            deathElapsed = 0.f;
            levelRenderer.update(dt, player, cubes, spikes, *finishCube, true, true);
            return;
        }
    }

    levelRenderer.update(dt, player, cubes, spikes, *finishCube, false, false);

    if (!restartRequested && player.getPosition().z < -500.f)
    {
        assets.setMusicDucking(0.18f);
        assets.playSound("assets/sounds/death_fall.wav", 90.f);
        deathPending = true;
        shakeOnDeath = false;
        deathElapsed = 0.f;
        return;
    }

    if (!cameraInitialized)
    {
        // Start with the player near the center of the view. The camera must
        // use the player's position because levels may start away from origin.
        const sf::Vector2f viewSize = window.getView().getSize();
        cameraAngle = player.getAngle();

        cameraPosition = {
            player.getPosition().x,
            player.getPosition().y,
            player.getPosition().z + viewSize.y / 4.f
        };
        cameraInitialized = true;
    }

    if (cameraInitialized && !instructionsShown)
    {
        instructionsShown = true;
        lastInstructedLevelIndex = levelIndex;
        assets.stopAllLoopingSounds();
        stateRequests.push(
            StateRequest(StateRequest::Type::Push,StateID::Instruct,levelIndex)
        );
    }

    const sf::Vector3f playerPosition = player.getPosition();
    const float newAngle = player.getAngle();
    const bool playerIsMoving =
        GameSettings::isActionPressed(GameSettings::KeyAction::MoveLeft)
        || GameSettings::isActionPressed(GameSettings::KeyAction::MoveRight)
        || (level.allowJump && GameSettings::isActionPressed(GameSettings::KeyAction::Jump));
    const bool cameraIsMoving =
        level.allowCameraPan
        && (GameSettings::isActionPressed(GameSettings::KeyAction::CameraLeft)
            || GameSettings::isActionPressed(GameSettings::KeyAction::CameraRight)
            || GameSettings::isActionPressed(GameSettings::KeyAction::CameraUp)
            || GameSettings::isActionPressed(GameSettings::KeyAction::CameraDown));

    // Rotation: keep the player's on-screen position unchanged.
    if (std::abs(newAngle - cameraAngle) > 0.0001f)
    {
        const sf::Vector2f oldForward = forwardAxis(cameraAngle);
        const float screenX = dot(oldForward,{playerPosition.x - cameraPosition.x,
                                              playerPosition.y - cameraPosition.y});

        const sf::Vector2f newForward = forwardAxis(newAngle);
        cameraPosition.x = playerPosition.x - newForward.x * screenX;
        cameraPosition.y = playerPosition.y - newForward.y * screenX;
        cameraAngle = newAngle;
    }

    const sf::Vector2f forward = forwardAxis(cameraAngle);

    // Edge scrolling: if the player is within edgeMargin of a window edge,
    // move the camera (and so the world) instead of letting the player go further.
    const sf::Vector2f viewSize = window.getView().getSize();
    const sf::Vector2f playerSize = player.getSize();

    // Allowed range for that offset, so the player rectangle stays inside the margins.
    const float minX = -viewSize.x / 2.f + edgeMargin;
    const float maxX =  viewSize.x / 2.f - edgeMargin - playerSize.x;
    const float minY = -viewSize.y / 2.f + edgeMargin;
    const float maxY =  viewSize.y / 2.f - edgeMargin - playerSize.y;

    const bool playerMoved =
        std::abs(playerPosition.x - previousPlayerPosition.x) > 1e-4f
        || std::abs(playerPosition.y - previousPlayerPosition.y) > 1e-4f
        || std::abs(playerPosition.z - previousPlayerPosition.z) > 1e-4f;

    if (cameraIsMoving)
    {
        cameraPanned = true;
        float horizontalMovement = 0.f;
        if (GameSettings::isActionPressed(GameSettings::KeyAction::CameraLeft))
            horizontalMovement -= cameraMoveSpeed * dt;
        if (GameSettings::isActionPressed(GameSettings::KeyAction::CameraRight))
            horizontalMovement += cameraMoveSpeed * dt;

        cameraPosition.x += forward.x * horizontalMovement;
        cameraPosition.y += forward.y * horizontalMovement;

        if (GameSettings::isActionPressed(GameSettings::KeyAction::CameraUp))
            cameraPosition.z += cameraMoveSpeed * dt;
        if (GameSettings::isActionPressed(GameSettings::KeyAction::CameraDown))
            cameraPosition.z -= cameraMoveSpeed * dt;
    }

    if (playerIsMoving)
    {
        cameraPanned = false;
        cameraFollowPending = true;
    }
    else if (playerMoved && !cameraPanned)
    {
        cameraFollowPending = true;
    }

    if (cameraFollowPending)
    {
        // Player movement restores the normal camera-follow behavior smoothly.
        const float currentOffsetX = dot(forward,{playerPosition.x - cameraPosition.x,
                                                  playerPosition.y - cameraPosition.y});
        const float currentOffsetY = playerPosition.z - cameraPosition.z;
        const float followOffsetX = (minX <= maxX)
            ? std::clamp(currentOffsetX,minX,maxX)
            : (minX + maxX) / 2.f;
        const float followOffsetY = (minY <= maxY)
            ? std::clamp(currentOffsetY,minY,maxY)
            : (minY + maxY) / 2.f;
        const float shiftX = currentOffsetX - followOffsetX;
        const sf::Vector3f targetCameraPosition = cameraPosition
            + sf::Vector3f(
                forward.x * shiftX,
                forward.y * shiftX,
                currentOffsetY - followOffsetY
            );
        const float followAmount = 1.f
            - std::exp(-cameraFollowResponsiveness * std::max(dt, 0.f));
        cameraPosition += (targetCameraPosition - cameraPosition) * followAmount;

        const sf::Vector3f remainingOffset(
            targetCameraPosition.x - cameraPosition.x,
            targetCameraPosition.y - cameraPosition.y,
            targetCameraPosition.z - cameraPosition.z
        );
        if (std::abs(remainingOffset.x) < 0.1f
            && std::abs(remainingOffset.y) < 0.1f
            && std::abs(remainingOffset.z) < 0.1f)
        {
            cameraPosition = targetCameraPosition;
            cameraFollowPending = false;
        }
    }

    // Let the camera follow below world z = 0, but stop it after a short fall.
    constexpr float lowestCameraWorldZ = -300.f;
    cameraPosition.z = std::max(
        cameraPosition.z,
        viewSize.y / 2.f + lowestCameraWorldZ
    );

    // Camera panning may move the player off-screen without killing them.
    // Death is based on the player's world position instead.
    constexpr float deathWorldZ = -300.f;
    const bool playerHasFallen =
        playerPosition.z + playerSize.y < deathWorldZ;
    if (!restartRequested && playerHasFallen)
    {
        assets.setMusicDucking(0.18f);
        assets.playSound("assets/sounds/death_fall.wav", 90.f);
        deathPending = true;
        shakeOnDeath = false;
        deathElapsed = 0.f;
        return;
    }

    if (!restartRequested && player.collidesWith(*finishCube))
    {
        assets.stopAllLoopingSounds();
        assets.stopMusic();
        assets.playSound("assets/sounds/level_complete.wav", 92.f);
        earnedStars = levelTime <= level.starTimes[0] ? 3
            : levelTime <= level.starTimes[1] ? 2
            : levelTime <= level.starTimes[2] ? 1
            : 0;
        LevelProgress::markCleared(levelIndex);
        LevelProgress::recordStars(levelIndex, earnedStars);
        LevelProgress::recordTime(levelIndex, levelTime);
        stateRequests.push(StateRequest(StateRequest::Type::Pop,StateID::Null));
        stateRequests.push(StateRequest(
            StateRequest::Type::Push,
            StateID::LevelComplete,
            levelIndex,
            levelTime,
            earnedStars
        ));
    }
}

void LevelState::render(sf::RenderWindow& window)
{
    sf::Vector2f shakeOffset(0.f,0.f);
    if (shakeOnDeath && deathPending)
    {
        const float progress = std::clamp(deathElapsed / deathImpactDelay,0.f,1.f);
        const float amplitude = 13.f * (1.f - progress);
        shakeOffset = {
            std::sin(deathElapsed * 71.f) * amplitude,
            std::cos(deathElapsed * 83.f) * amplitude
        };
    }

    const sf::Vector3f playerPosition = player.getPosition();
    const float playerAngle = player.getAngle();
    const sf::Vector2f forward = forwardAxis(playerAngle);
    worldView.setCenter({
        forwardPosition(cameraPosition,forward) - shakeOffset.x,
        -cameraPosition.z - shakeOffset.y
    });
    Display::setView(window,worldView);

    levelRenderer.renderWorld(
        window,
        worldView,
        player,
        cubes,
        spikes,
        *finishCube,
        deathPending && shakeOnDeath
    );

    Display::setView(window,Display::virtualCenter - shakeOffset);
    levelRenderer.renderScreenOverlay(window, shakeOffset);

    UIStyle::drawPanel(window, {{24.f, 24.f}, {200.f, 70.f}});
    timerCaption.setPosition({42.f, 34.f});
    timerText.setString(formatTime(levelTime));
    timerText.setPosition({42.f, 50.f});
    UIStyle::drawTextWithShadow(window, timerCaption);
    UIStyle::drawTextWithShadow(window, timerText);

    if (GameSettings::showAngleIndicator)
    {
        const bool rotBlocked = GameSettings::showRotationFeedback
            && player.getRotationBlockedTimer() > 0.f;
        UIStyle::drawPanel(
            window,
            {{240.f, 24.f}, {204.f, 102.f}},
            rotBlocked ? UITheme::coral : UITheme::accent
        );
        const sf::Vector2f dialCenter{342.f, 64.f};
        drawCompassReticle(window, dialCenter, 28.f);
        angleIndicator.setPosition(dialCenter);
        angleIndicator.setRotation(sf::degrees(-playerAngle * 180.f / 3.14159265358979323846f));
        angleIndicator.setFillColor(rotBlocked ? UITheme::coral : UITheme::accentHover);
        window.draw(angleIndicator);
        angleText.setString("ANGLE  " + formatAngle(playerAngle) + " deg");
        UITheme::centerText(angleText, {342.f, 108.f});
        UIStyle::drawTextWithShadow(window, angleText);

        if (rotBlocked)
        {
            UITheme::centerText(rotationBlockedText, {408.f, 40.f});
            UIStyle::drawTextWithShadow(window, rotationBlockedText);
        }
    }

    renderMinimap(window, player, cubes, spikes, *finishCube, radarCaption, radarModeText);

    Display::setView(window,Display::virtualCenter);

    if (deathPending)
    {
        if (shakeOnDeath && deathElapsed < 0.16f)
        {
            const float flashRatio = 1.f - (deathElapsed / 0.16f);
            sf::RectangleShape flash(Display::virtualResolution);
            flash.setFillColor(sf::Color(
                UITheme::coral.r,
                UITheme::coral.g,
                UITheme::coral.b,
                static_cast<std::uint8_t>(92.f * flashRatio * flashRatio)
            ));
            window.draw(flash);
        }

        const float delay = fastRestart ? 0.f : deathImpactDelay;
        const float closeDur = fastRestart ? restartCloseDuration : deathCloseDuration;
        const float closeProgress = easeInOutCubic(
            std::clamp((deathElapsed - delay) / closeDur, 0.f, 1.f)
        );
        drawShutterTransition(
            window,
            closeProgress,
            shakeOnDeath ? UITheme::coral : UITheme::accent
        );
    }
    else
    {
        const float openT = std::clamp(fadeInElapsed / entryOpenDuration, 0.f, 1.f);
        drawShutterTransition(window, 1.f - easeOutCubic(openT), UITheme::accent);
    }
}