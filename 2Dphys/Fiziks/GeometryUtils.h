#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <vector>
#include <algorithm>
#include <cmath>
#include <iostream>
#include "ClipperWrapper.h"
#include "CollisionDetection.h"
#include "Camera.h"
#include "Renderer.h"

#define M_PI 3.14159265358979323846264338327950288

namespace GeometryUtils {


    // Calculate AABB for a polygon
    inline void calculateAABB(const std::vector<glm::vec2>& vertices, glm::vec2& min, glm::vec2& max) {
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

    // Calculate polygon area (signed)
    inline float calculateArea(const std::vector<glm::vec2>& vertices) {
        if (vertices.size() < 3) return 0.0f;

        float area = 0.0f;
        for (size_t i = 0; i < vertices.size(); i++) {
            size_t j = (i + 1) % vertices.size();
            area += vertices[i].x * vertices[j].y;
            area -= vertices[j].x * vertices[i].y;
        }
        return std::abs(area) * 0.5f;
    }

    // Find the closest point on a line segment to a given point
    inline glm::vec2 closestPointOnSegment(const glm::vec2& p, const glm::vec2& a, const glm::vec2& b) {
        glm::vec2 ab = b - a;
        float t = glm::dot(p - a, ab) / glm::dot(ab, ab);
        t = glm::clamp(t, 0.0f, 1.0f);
        return a + t * ab;
    }

    // Find the closest edge and point on a polygon to a given point
    struct ClosestEdgeResult {
        int edgeIndex;          // Index of the first vertex of the closest edge
        glm::vec2 closestPoint; // Closest point on the edge
        float distance;         // Distance to the point
    };

    inline ClosestEdgeResult findClosestEdge(const glm::vec2& point, const std::vector<glm::vec2>& vertices) {
        ClosestEdgeResult result;
        result.distance = std::numeric_limits<float>::max();
        result.edgeIndex = -1;

        for (size_t i = 0; i < vertices.size(); i++) {
            size_t j = (i + 1) % vertices.size();
            glm::vec2 closest = closestPointOnSegment(point, vertices[i], vertices[j]);
            float dist = glm::length(closest - point);

            if (dist < result.distance) {
                result.distance = dist;
                result.closestPoint = closest;
                result.edgeIndex = static_cast<int>(i);
            }
        }

        return result;
    }

    // Generate a chip polygon for boolean subtraction
    // Creates a roughly circular/elliptical chip shape with random variation
    inline std::vector<glm::vec2> generateChipPolygon(
        const glm::vec2& impactPoint,
        const glm::vec2& impactDir,
        float impactStrength,
        int vertexCount = 6
    ) {
        std::vector<glm::vec2> chip;

        // Determine chip size based on impact strength
        float chipRadius = glm::clamp(impactStrength * 0.15f, 0.15f, 0.6f);

        // Create perpendicular vector to impact direction
        glm::vec2 perpDir(impactDir.y, -impactDir.x);

        // Generate vertices in a roughly circular pattern
        // Bias the shape to be elongated in the impact direction
        vertexCount = glm::clamp(vertexCount, 5, 8);

        for (int i = 0; i < vertexCount; i++) {
            float angle = (2.0f * M_PI * i) / vertexCount;

            // Use impact direction as the "forward" direction
            float cosAngle = std::cos(angle);
            float sinAngle = std::sin(angle);

            // Create elliptical shape: wider perpendicular to impact, narrower along impact
            float radiusVariation = 0.7f + (rand() % 60) / 100.0f; // 0.7 - 1.3
            float radiusX = chipRadius * radiusVariation * 1.2f;  // Wider perpendicular
            float radiusY = chipRadius * radiusVariation * 0.8f;  // Narrower along impact

            // Rotate the ellipse to align with impact direction
            glm::vec2 offset = perpDir * (radiusX * cosAngle) + impactDir * (radiusY * sinAngle);

            chip.push_back(impactPoint + offset);
        }

        return chip;
    }

    // Check if a point is inside a polygon (for polygon clipping)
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

    // Subtract chip polygon from original using Clipper2 Boolean operations
    inline std::vector<glm::vec2> subtractChip(
        const std::vector<glm::vec2>& original,
        const std::vector<glm::vec2>& chip
    ) {
        std::cout << "=== Chip Subtraction (Clipper2) ===" << std::endl;
        std::cout << "Chip vertices: " << chip.size() << std::endl;
        std::cout << "Original vertices: " << original.size() << std::endl;

        if (chip.size() < 3 || original.size() < 3) {
            std::cout << "Invalid polygon(s), returning original" << std::endl;
            return original;
        }
        // Use Clipper2 for proper Boolean subtraction
        std::vector<glm::vec2> result = ClipperWrapper::subtractPolygon(original, chip);

        std::cout << "Result vertices: " << result.size() << std::endl;

        if (result.size() < 3) {
            std::cout << "WARNING: Subtraction resulted in invalid polygon, returning original" << std::endl;
            return original;
        }

        std::cout << "Chip subtraction successful using Clipper2!" << std::endl;
        return result;
    }

    // Calculate polygon centroid
    inline glm::vec2 calculateCentroid(const std::vector<glm::vec2>& vertices) {
        if (vertices.empty()) return glm::vec2(0.0f);

        glm::vec2 centroid(0.0f);
        for (const auto& v : vertices) {
            centroid += v;
        }
        return centroid / static_cast<float>(vertices.size());
    }

    // Ensure vertices are in counter-clockwise order
    inline void ensureCCW(std::vector<glm::vec2>& vertices) {
        if (vertices.size() < 3) return;

        float area = 0.0f;
        for (size_t i = 0; i < vertices.size(); i++) {
            size_t j = (i + 1) % vertices.size();
            area += vertices[i].x * vertices[j].y;
            area -= vertices[j].x * vertices[i].y;
        }

        // If clockwise (negative area), reverse
        if (area < 0.0f) {
            std::reverse(vertices.begin(), vertices.end());
        }
    }

    // Transform vertices from local to world space
    inline std::vector<glm::vec2> toWorldSpace(
        const std::vector<glm::vec2>& localVertices,
        const glm::vec2& position,
        float rotation
    ) {
        std::vector<glm::vec2> worldVerts;
        worldVerts.reserve(localVertices.size());

        float cosR = std::cos(rotation);
        float sinR = std::sin(rotation);

        for (const auto& v : localVertices) {
            glm::vec2 rotated;
            rotated.x = v.x * cosR - v.y * sinR;
            rotated.y = v.x * sinR + v.y * cosR;
            worldVerts.push_back(rotated + position);
        }

        return worldVerts;
    }

    // Transform a point from world to local space
    inline glm::vec2 toLocalSpace(
        const glm::vec2& worldPoint,
        const glm::vec2& position,
        float rotation
    ) {
        glm::vec2 relative = worldPoint - position;

        float cosR = std::cos(-rotation);
        float sinR = std::sin(-rotation);

        glm::vec2 local;
        local.x = relative.x * cosR - relative.y * sinR;
        local.y = relative.x * sinR + relative.y * cosR;

        return local;
    }

    // Split polygon along a line
    inline std::vector<std::vector<glm::vec2>> splitPolygonByLine(
        const std::vector<glm::vec2>& polygon,
        const glm::vec2& lineStart,
        const glm::vec2& lineEnd)
    {
        std::vector<std::vector<glm::vec2>> result;
        if (polygon.size() < 3) return result;

        std::vector<glm::vec2> side1, side2;

        auto sign = [](const glm::vec2& ls, const glm::vec2& le, const glm::vec2& p) {
            return (le.x - ls.x) * (p.y - ls.y) - (le.y - ls.y) * (p.x - ls.x);
            };

        for (size_t i = 0; i < polygon.size(); i++) {
            size_t j = (i + 1) % polygon.size();
            glm::vec2 p1 = polygon[i];
            glm::vec2 p2 = polygon[j];

            float s1 = sign(lineStart, lineEnd, p1);
            float s2 = sign(lineStart, lineEnd, p2);

            if (s1 >= 0) side1.push_back(p1);
            if (s1 <= 0) side2.push_back(p1);

            if (s1 * s2 < 0) {
                glm::vec2 dir = p2 - p1;
                glm::vec2 lineDir = lineEnd - lineStart;
                float denom = dir.x * lineDir.y - dir.y * lineDir.x;

                if (std::abs(denom) > 0.0001f) {
                    float t = ((lineStart.x - p1.x) * lineDir.y - (lineStart.y - p1.y) * lineDir.x) / denom;
                    glm::vec2 intersection = p1 + dir * t;
                    side1.push_back(intersection);
                    side2.push_back(intersection);
                }
            }
        }

        if (side1.size() >= 3) result.push_back(side1);
        if (side2.size() >= 3) result.push_back(side2);

        return result;
    }

    inline glm::vec2 ScreenToWorld(
        const glm::vec2& localCoords,
        float depth = 0.0f // 0 = near plane, 1 = far plane (usually 0 for 2D)
    )
    {
        // 1. Fetch required data
        const glm::mat4 invViewProj =
            glm::inverse(Camera::getViewProjectionMatrix());

        const glm::vec2 screen =
            Renderer::getScreenDimensions();

        // 2. Convert screen space → Normalized Device Coordinates
        //    Screen (0,0) top-left → NDC (-1,+1)
        glm::vec4 ndc;
        ndc.x = (2.0f * localCoords.x) / screen.x - 1.0f;
        ndc.y = 1.0f - (2.0f * localCoords.y) / screen.y;
        ndc.z = depth * 2.0f - 1.0f;
        ndc.w = 1.0f;

        // 3. Transform NDC → world space
        glm::vec4 world = invViewProj * ndc;

        // 4. Perspective divide
        if (world.w != 0.0f)
            world /= world.w;

        return glm::vec2(world.x, world.y);
    }


}  // namespace GeometryUtils