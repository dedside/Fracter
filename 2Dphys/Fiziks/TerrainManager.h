#pragma once

#include "Entity.h"
#include "RigidBody.h"
#include <glm/glm.hpp>
#include <vector>
#include <memory>

// Represents a static terrain piece (ground, platforms, etc.)
struct TerrainPiece {
    std::vector<glm::vec2> vertices; // Polygon vertices in world space
    glm::vec4 color;
    bool isConvex;

    TerrainPiece()
        : color(0.3f, 0.3f, 0.3f, 1.0f)
        , isConvex(true)
    {}

    // Get axis-aligned bounding box for broad phase
    void getBounds(glm::vec2& min, glm::vec2& max) const {
        if (vertices.empty()) {
            min = max = glm::vec2(0.0f);
            return;
        }

        min = max = vertices[0];
        for (const auto& v : vertices) {
            min.x = std::min(min.x, v.x);
            min.y = std::min(min.y, v.y);
            max.x = std::max(max.x, v.x);
            max.y = std::max(max.y, v.y);
        }
    }
};

class TerrainManager {
public:
    TerrainManager() {}

    // Add a terrain piece
    void addTerrain(const TerrainPiece& terrain) {
        m_terrainPieces.push_back(terrain);
    }

    // Create a simple flat ground
    void createFlatGround(float y, float width = 100.0f) {
        TerrainPiece ground;
        float halfWidth = width * 0.5f;
        float thickness = 1.0f;

        ground.vertices = {
            glm::vec2(-halfWidth, y - thickness),
            glm::vec2(halfWidth, y - thickness),
            glm::vec2(halfWidth, y),
            glm::vec2(-halfWidth, y)
        };
        ground.color = glm::vec4(0.2f, 0.25f, 0.2f, 1.0f); // Dark green
        ground.isConvex = true;

        addTerrain(ground);
    }

    // Create a platform
    void createPlatform(const glm::vec2& position, float width, float thickness = 0.5f) {
        TerrainPiece platform;
        float hw = width * 0.5f;
        float ht = thickness * 0.5f;

        platform.vertices = {
            glm::vec2(position.x - hw, position.y - ht),
            glm::vec2(position.x + hw, position.y - ht),
            glm::vec2(position.x + hw, position.y + ht),
            glm::vec2(position.x - hw, position.y + ht)
        };
        platform.color = glm::vec4(0.4f, 0.35f, 0.3f, 1.0f); // Brown
        platform.isConvex = true;

        addTerrain(platform);
    }

    // Create sloped terrain
    void createSlope(const glm::vec2& start, const glm::vec2& end, float thickness = 1.0f) {
        TerrainPiece slope;

        glm::vec2 dir = end - start;
        glm::vec2 perp = glm::normalize(glm::vec2(-dir.y, dir.x)) * thickness;

        slope.vertices = {
            start - perp,
            end - perp,
            end,
            start
        };
        slope.color = glm::vec4(0.25f, 0.3f, 0.25f, 1.0f);
        slope.isConvex = true;

        addTerrain(slope);
    }

    // Clear all terrain
    void clear() {
        m_terrainPieces.clear();
    }

    // Get all terrain pieces
    const std::vector<TerrainPiece>& getTerrainPieces() const {
        return m_terrainPieces;
    }

    // Check if a point is inside any terrain
    bool isPointInTerrain(const glm::vec2& point) const {
        for (const auto& terrain : m_terrainPieces) {
            if (pointInPolygon(point, terrain.vertices)) {
                return true;
            }
        }
        return false;
    }

private:
    std::vector<TerrainPiece> m_terrainPieces;

    // Point-in-polygon test
    bool pointInPolygon(const glm::vec2& point, const std::vector<glm::vec2>& polygon) const {
        bool inside = false;
        size_t n = polygon.size();

        for (size_t i = 0, j = n - 1; i < n; j = i++) {
            if (((polygon[i].y > point.y) != (polygon[j].y > point.y)) &&
                (point.x < (polygon[j].x - polygon[i].x) * (point.y - polygon[i].y) /
                    (polygon[j].y - polygon[i].y) + polygon[i].x)) {
                inside = !inside;
            }
        }

        return inside;
    }
};