#pragma once

#include <glm/glm.hpp>
#include "TerrainManager.h"
#include <vector>
#include <limits>
#include <cmath>

class RigidBody;

struct CollisionInfo {
    bool hasCollision;
    glm::vec2 normal;       // Collision normal (points from terrain to body)
    float depth;            // Penetration depth
    glm::vec2 contactPoint; // Point of contact in world space

    CollisionInfo() : hasCollision(false), normal(0.0f), depth(0.0f), contactPoint(0.0f) {}
};

namespace CollisionDetection {

    // Helper: Get the perpendicular normal to an edge
    inline glm::vec2 getEdgeNormal(const glm::vec2& a, const glm::vec2& b) {
        glm::vec2 edge = b - a;
        glm::vec2 normal(-edge.y, edge.x); // Perpendicular
        float length = glm::length(normal);
        if (length > 0.0001f) {
            return normal / length;
        }
        return glm::vec2(0.0f, 1.0f);
    }

    // Helper: Project polygon onto an axis
    inline void projectPolygon(const std::vector<glm::vec2>& vertices, const glm::vec2& axis, float& min, float& max) {
        min = max = glm::dot(vertices[0], axis);

        for (size_t i = 1; i < vertices.size(); i++) {
            float projection = glm::dot(vertices[i], axis);
            if (projection < min) min = projection;
            if (projection > max) max = projection;
        }
    }

    // Helper: Check if there's overlap between two projections
    inline bool overlaps(float minA, float maxA, float minB, float maxB, float& overlap) {
        if (maxA < minB || maxB < minA) {
            return false; // No overlap
        }

        // Calculate overlap amount
        overlap = std::min(maxA, maxB) - std::max(minA, minB);
        return true;
    }

    // SAT (Separating Axis Theorem) collision detection between two convex polygons
    inline CollisionInfo checkPolygonCollision(
        const std::vector<glm::vec2>& bodyVerts,
        const std::vector<glm::vec2>& terrainVerts
    ) {
        CollisionInfo info;

        if (bodyVerts.size() < 3 || terrainVerts.size() < 3) {
            return info; // Invalid polygons
        }

        float minOverlap = std::numeric_limits<float>::max();
        glm::vec2 smallestAxis(0.0f);

        // Test all edges from both polygons as potential separating axes
        std::vector<glm::vec2> axes;

        // Get axes from body edges
        for (size_t i = 0; i < bodyVerts.size(); i++) {
            size_t j = (i + 1) % bodyVerts.size();
            glm::vec2 normal = getEdgeNormal(bodyVerts[i], bodyVerts[j]);
            axes.push_back(normal);
        }

        // Get axes from terrain edges
        for (size_t i = 0; i < terrainVerts.size(); i++) {
            size_t j = (i + 1) % terrainVerts.size();
            glm::vec2 normal = getEdgeNormal(terrainVerts[i], terrainVerts[j]);
            axes.push_back(normal);
        }

        // Test each axis
        for (const auto& axis : axes) {
            float minBody, maxBody, minTerrain, maxTerrain;

            projectPolygon(bodyVerts, axis, minBody, maxBody);
            projectPolygon(terrainVerts, axis, minTerrain, maxTerrain);

            float overlap;
            if (!overlaps(minBody, maxBody, minTerrain, maxTerrain, overlap)) {
                // Found a separating axis - no collision
                return info;
            }

            // Track the axis with minimum overlap (this is our collision normal)
            if (overlap < minOverlap) {
                minOverlap = overlap;
                smallestAxis = axis;
            }
        }

        // No separating axis found - polygons are colliding
        info.hasCollision = true;
        info.depth = minOverlap;
        info.normal = smallestAxis;

        // Make sure normal points from terrain to body
        // Calculate center of body
        glm::vec2 bodyCenter(0.0f);
        for (const auto& v : bodyVerts) {
            bodyCenter += v;
        }
        bodyCenter /= static_cast<float>(bodyVerts.size());

        // Calculate center of terrain
        glm::vec2 terrainCenter(0.0f);
        for (const auto& v : terrainVerts) {
            terrainCenter += v;
        }
        terrainCenter /= static_cast<float>(terrainVerts.size());

        glm::vec2 direction = bodyCenter - terrainCenter;
        if (glm::dot(info.normal, direction) < 0) {
            info.normal = -info.normal;
        }

        // Find contact point (approximate as the deepest penetrating vertex)
        float maxDepth = -std::numeric_limits<float>::max();
        info.contactPoint = bodyCenter;

        for (const auto& vertex : bodyVerts) {
            float depth = glm::dot(vertex, info.normal);
            if (depth > maxDepth) {
                maxDepth = depth;
                info.contactPoint = vertex;
            }
        }

        return info;
    }

    // Check collision between a rigid body and a terrain piece
    inline CollisionInfo checkTerrainCollision(RigidBody* body, const TerrainPiece& terrain) {
        if (!body || body->perimeterVertices.size() < 3 || terrain.vertices.size() < 3) {
            return CollisionInfo();
        }

        // Get body vertices in world space
        std::vector<glm::vec2> bodyWorldVerts = body->getWorldPerimeterVertices();

        // Terrain vertices are already in world space
        const std::vector<glm::vec2>& terrainVerts = terrain.vertices;

        // Perform SAT collision detection
        return checkPolygonCollision(bodyWorldVerts, terrainVerts);
    }

    // Resolve collision by separating bodies and adjusting velocities
    inline void resolveCollision(RigidBody* body, const CollisionInfo& collision) {
        if (!collision.hasCollision) return;

        // Step 1: Separate the bodies (position correction)
        body->position += collision.normal * collision.depth;

        // Step 2: Calculate relative velocity at contact point
        float velocityAlongNormal = glm::dot(body->velocity, collision.normal);

        // Step 3: Only resolve if objects are moving towards each other
        if (velocityAlongNormal < 0) {
            // Calculate impulse scalar (simplified - no rotation for terrain collision)
            float e = body->restitution; // Coefficient of restitution (bounciness)
            float j = -(1.0f + e) * velocityAlongNormal;
            j /= (1.0f / body->mass); // Terrain has infinite mass

            // Apply impulse to velocity
            glm::vec2 impulse = j * collision.normal;
            body->velocity += impulse / body->mass;

            // Apply friction
            glm::vec2 tangent(-collision.normal.y, collision.normal.x);
            float velocityAlongTangent = glm::dot(body->velocity, tangent);

            if (std::abs(velocityAlongTangent) > 0.001f) {
                float frictionImpulse = -velocityAlongTangent * body->friction;
                frictionImpulse = glm::clamp(frictionImpulse, -std::abs(j), std::abs(j));

                body->velocity += tangent * frictionImpulse / body->mass;
            }

            // Reduce angular velocity due to contact (simulated friction)
            body->angularVelocity *= 0.95f;
        }
    }

    // Helper: Check if a point is inside a polygon
    inline bool pointInPolygon(const glm::vec2& point, const std::vector<glm::vec2>& polygon) {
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

    // Simple AABB (Axis-Aligned Bounding Box) overlap test for broad-phase
    inline bool aabbOverlap(
        const glm::vec2& minA, const glm::vec2& maxA,
        const glm::vec2& minB, const glm::vec2& maxB
    ) {
        return (minA.x <= maxB.x && maxA.x >= minB.x &&
            minA.y <= maxB.y && maxA.y >= minB.y);
    }

}