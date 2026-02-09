#pragma once

#include <glm/glm.hpp>
#include <vector>
#include <cmath>
#include <algorithm>

struct RigidBody {
    // Physical properties
    glm::vec2 position;
    glm::vec2 velocity;
    float angularVelocity;
    float rotation; // In radians
    float mass;
    float restitution; // Bounciness (0-1)
    float friction;
    float momentOfInertia;

    // Geometry storage - separate arrays for clean modification
    std::vector<glm::vec2> perimeterVertices;  // Vertices forming the shape outline (local space, CCW order)
    std::vector<glm::vec2> crackVertices;      // Vertices for crack endpoints (local space)
    std::vector<uint32_t> crackIndices;        // Indices into crackVertices (pairs: start, end, start, end...)

    // Visual properties
    glm::vec4 color;

    // Physics state
    bool isStatic;
    bool affectedByGravity;

    // Get world-space perimeter vertices
    std::vector<glm::vec2> getWorldPerimeterVertices() const {
        std::vector<glm::vec2> worldVerts;
        worldVerts.reserve(perimeterVertices.size());

        float cosR = std::cos(rotation);
        float sinR = std::sin(rotation);

        for (const auto& v : perimeterVertices) {
            glm::vec2 rotated;
            rotated.x = v.x * cosR - v.y * sinR;
            rotated.y = v.x * sinR + v.y * cosR;
            worldVerts.push_back(rotated + position);
        }

        return worldVerts;
    }

    // Get world-space crack vertices
    std::vector<glm::vec2> getWorldCrackVertices() const {
        std::vector<glm::vec2> worldVerts;
        worldVerts.reserve(crackVertices.size());

        float cosR = std::cos(rotation);
        float sinR = std::sin(rotation);

        for (const auto& v : crackVertices) {
            glm::vec2 rotated;
            rotated.x = v.x * cosR - v.y * sinR;
            rotated.y = v.x * sinR + v.y * cosR;
            worldVerts.push_back(rotated + position);
        }

        return worldVerts;
    }

    // Calculate centroid of perimeter
    glm::vec2 calculateCentroid() const {
        if (perimeterVertices.empty()) return glm::vec2(0.0f);

        glm::vec2 centroid(0.0f);
        for (const auto& v : perimeterVertices) {
            centroid += v;
        }
        return centroid / static_cast<float>(perimeterVertices.size());
    }

    // Calculate area (for mass calculation)
    float calculateArea() const {
        if (perimeterVertices.size() < 3) return 0.0f;

        float area = 0.0f;
        for (size_t i = 0; i < perimeterVertices.size(); i++) {
            size_t j = (i + 1) % perimeterVertices.size();
            area += perimeterVertices[i].x * perimeterVertices[j].y;
            area -= perimeterVertices[j].x * perimeterVertices[i].y;
        }
        return std::abs(area) * 0.5f;
    }

    inline float calculateMomentOfInertia(const RigidBody* body) {
        if (!body || body->perimeterVertices.empty()) {
            return 1.0f;
        }

        if (body->isStatic) {
            return 1.0f;
        }

        const std::vector<glm::vec2>& verts = body->perimeterVertices;
        size_t n = verts.size();

        // Special case for rectangle (4 vertices)
        if (n == 4) {
            float minX = verts[0].x, maxX = verts[0].x;
            float minY = verts[0].y, maxY = verts[0].y;

            for (const auto& v : verts) {
                minX = std::min(minX, v.x);
                maxX = std::max(maxX, v.x);
                minY = std::min(minY, v.y);
                maxY = std::max(maxY, v.y);
            }

            float width = maxX - minX;
            float height = maxY - minY;

            bool isRect = true;
            for (const auto& v : verts) {
                bool atCorner = (std::abs(v.x - minX) < 0.001f || std::abs(v.x - maxX) < 0.001f) &&
                    (std::abs(v.y - minY) < 0.001f || std::abs(v.y - maxY) < 0.001f);
                if (!atCorner) {
                    isRect = false;
                    break;
                }
            }

            if (isRect) {
                return (body->mass / 12.0f) * (width * width + height * height);
            }
        }

        // General polygon moment of inertia
        float numerator = 0.0f;
        float denominator = 0.0f;

        for (size_t i = 0; i < n; ++i) {
            size_t j = (i + 1) % n;
            const glm::vec2& v1 = verts[i];
            const glm::vec2& v2 = verts[j];

            float cross = v1.x * v2.y - v1.y * v2.x;
            float v1LengthSq = glm::dot(v1, v1);
            float v1DotV2 = glm::dot(v1, v2);
            float v2LengthSq = glm::dot(v2, v2);

            numerator += cross * (v1LengthSq + v1DotV2 + v2LengthSq);
            denominator += cross;
        }

        float area = std::abs(denominator) / 2.0f;
        if (area < 0.0001f) {
            return body->mass * 0.1f;
        }

        float density = body->mass / area;
        float I = (density / 6.0f) * std::abs(numerator);

        if (I < 0.0001f) {
            I = body->mass * 0.1f;
        }

        return I;
    }

    RigidBody()
        : position(0.0f)
        , velocity(0.0f)
        , angularVelocity(0.0f)
        , rotation(0.0f)
        , mass(1.0f)
        , restitution(0.3f)
        , friction(0.5f)
        , momentOfInertia(calculateMomentOfInertia(this))
        , color(1.0f)
        , isStatic(false)
        , affectedByGravity(true)
    {
    }

    // Recenter vertices around centroid
    void recenterVertices() {
        glm::vec2 centroid = calculateCentroid();

        // Shift perimeter vertices
        for (auto& v : perimeterVertices) {
            v -= centroid;
        }

        // Shift crack vertices
        for (auto& v : crackVertices) {
            v -= centroid;
        }

        // Update world position
        position += centroid;
    }
};