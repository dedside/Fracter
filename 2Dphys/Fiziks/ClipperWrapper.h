#pragma once

#include <glm/glm.hpp>
#include <vector>
#include <iostream>
#define CLIPPER2_HEADER_ONLY
#include "clipper2/clipper.h"

namespace ClipperWrapper {

    // Convert glm::vec2 vertices to Clipper2 PathD
    inline Clipper2Lib::PathD toClipperPath(const std::vector<glm::vec2>& vertices) {
        Clipper2Lib::PathD path;
        path.reserve(vertices.size());

        for (const auto& v : vertices) {
            path.push_back(Clipper2Lib::PointD(v.x, v.y));
        }

        return path;
    }

    // Convert Clipper2 PathD to glm::vec2 vertices
    inline std::vector<glm::vec2> fromClipperPath(const Clipper2Lib::PathD& path) {
        std::vector<glm::vec2> vertices;
        vertices.reserve(path.size());

        for (const auto& p : path) {
            vertices.push_back(glm::vec2(p.x, p.y));
        }

        return vertices;
    }

    // Calculate polygon area (for debugging)
    inline double calculateArea(const std::vector<glm::vec2>& vertices) {
        if (vertices.size() < 3) return 0.0;

        double area = 0.0;
        for (size_t i = 0; i < vertices.size(); i++) {
            size_t j = (i + 1) % vertices.size();
            area += vertices[i].x * vertices[j].y;
            area -= vertices[j].x * vertices[i].y;
        }
        return std::abs(area) * 0.5;
    }

    // Check if two polygons overlap (simple AABB check)
    inline bool polygonsOverlap(const std::vector<glm::vec2>& poly1, const std::vector<glm::vec2>& poly2) {
        if (poly1.empty() || poly2.empty()) return false;

        // Calculate AABB for poly1
        glm::vec2 min1 = poly1[0], max1 = poly1[0];
        for (const auto& v : poly1) {
            min1.x = std::min(min1.x, v.x);
            min1.y = std::min(min1.y, v.y);
            max1.x = std::max(max1.x, v.x);
            max1.y = std::max(max1.y, v.y);
        }

        // Calculate AABB for poly2
        glm::vec2 min2 = poly2[0], max2 = poly2[0];
        for (const auto& v : poly2) {
            min2.x = std::min(min2.x, v.x);
            min2.y = std::min(min2.y, v.y);
            max2.x = std::max(max2.x, v.x);
            max2.y = std::max(max2.y, v.y);
        }

        // Check overlap
        return !(max1.x < min2.x || max2.x < min1.x ||
            max1.y < min2.y || max2.y < min1.y);
    }

    // Subtract chip polygon from original polygon (boolean difference)
    inline std::vector<glm::vec2> subtractPolygon(
        const std::vector<glm::vec2>& original,
        const std::vector<glm::vec2>& chip
    ) {
        std::cout << "\n=== ClipperWrapper::subtractPolygon ===" << std::endl;

        if (original.size() < 3 || chip.size() < 3) {
            std::cout << "ERROR: Invalid polygon sizes (original=" << original.size()
                << ", chip=" << chip.size() << ")" << std::endl;
            return original;
        }

        // Calculate areas
        double originalArea = calculateArea(original);
        double chipArea = calculateArea(chip);

        std::cout << "Original polygon: " << original.size() << " vertices, area=" << originalArea << std::endl;
        std::cout << "Chip polygon: " << chip.size() << " vertices, area=" << chipArea << std::endl;

        // Check if chip is too small relative to original
        double areaRatio = chipArea / originalArea;
        std::cout << "Area ratio (chip/original): " << areaRatio << std::endl;

        // Minimum area threshold - if chip is less than 0.1% of original, it's too small
        if (areaRatio < 0.001) {
            std::cout << "WARNING: Chip too small (ratio=" << areaRatio
                << "), but attempting subtraction anyway..." << std::endl;
        }

        // Check if polygons overlap
        if (!polygonsOverlap(original, chip)) {
            std::cout << "WARNING: Polygons don't overlap (AABB check), returning original" << std::endl;
            return original;
        }

        // Convert to Clipper2 format
        Clipper2Lib::PathD originalPath = toClipperPath(original);
        Clipper2Lib::PathD chipPath = toClipperPath(chip);

        std::cout << "Converted to Clipper paths" << std::endl;

        // Verify Clipper sees valid areas
        double clipperOriginalArea = std::abs(Clipper2Lib::Area(originalPath));
        double clipperChipArea = std::abs(Clipper2Lib::Area(chipPath));

        std::cout << "Clipper areas: original=" << clipperOriginalArea
            << ", chip=" << clipperChipArea << std::endl;

        // Create paths containers
        Clipper2Lib::PathsD subject;
        subject.push_back(originalPath);

        Clipper2Lib::PathsD clip;
        clip.push_back(chipPath);

        // Perform boolean difference (original - chip)
        std::cout << "Performing Clipper2::Difference..." << std::endl;
        Clipper2Lib::PathsD solution = Clipper2Lib::Difference(subject, clip, Clipper2Lib::FillRule::NonZero);

        std::cout << "Clipper returned " << solution.size() << " polygons" << std::endl;

        // Handle result
        if (solution.empty()) {
            std::cout << "ERROR: Clipper returned empty solution!" << std::endl;
            std::cout << "  This usually means the chip completely removed the polygon" << std::endl;
            std::cout << "  OR there was no actual overlap detected by Clipper" << std::endl;
            std::cout << "  Returning original as fallback" << std::endl;
            return original;
        }

        // Debug: Print all solution polygons
        for (size_t i = 0; i < solution.size(); i++) {
            double solutionArea = std::abs(Clipper2Lib::Area(solution[i]));
            std::cout << "  Solution[" << i << "]: " << solution[i].size()
                << " vertices, area=" << solutionArea << std::endl;
        }

        // Take the largest resulting polygon (in case difference creates multiple pieces)
        size_t largestIndex = 0;
        double largestArea = 0.0;

        for (size_t i = 0; i < solution.size(); i++) {
            double area = std::abs(Clipper2Lib::Area(solution[i]));
            if (area > largestArea) {
                largestArea = area;
                largestIndex = i;
            }
        }

        std::cout << "Selected polygon[" << largestIndex << "] with area=" << largestArea << std::endl;

        // Convert back to glm::vec2
        std::vector<glm::vec2> result = fromClipperPath(solution[largestIndex]);

        std::cout << "Final result: " << result.size() << " vertices" << std::endl;
        std::cout << "Area reduction: " << originalArea << " -> " << calculateArea(result)
            << " (difference: " << (originalArea - calculateArea(result)) << ")" << std::endl;
        std::cout << "=== End subtraction ===" << std::endl << std::endl;

        return result;
    }

    // Union two polygons together
    inline std::vector<glm::vec2> unionPolygons(
        const std::vector<glm::vec2>& poly1,
        const std::vector<glm::vec2>& poly2
    ) {
        if (poly1.size() < 3) return poly2;
        if (poly2.size() < 3) return poly1;

        Clipper2Lib::PathsD subject;
        subject.push_back(toClipperPath(poly1));

        Clipper2Lib::PathsD clip;
        clip.push_back(toClipperPath(poly2));

        Clipper2Lib::PathsD solution = Clipper2Lib::Union(subject, clip, Clipper2Lib::FillRule::NonZero);

        if (solution.empty()) return poly1;

        return fromClipperPath(solution[0]);
    }

    // Intersect two polygons
    inline std::vector<glm::vec2> intersectPolygons(
        const std::vector<glm::vec2>& poly1,
        const std::vector<glm::vec2>& poly2
    ) {
        if (poly1.size() < 3 || poly2.size() < 3) {
            return std::vector<glm::vec2>();
        }

        Clipper2Lib::PathsD subject;
        subject.push_back(toClipperPath(poly1));

        Clipper2Lib::PathsD clip;
        clip.push_back(toClipperPath(poly2));

        Clipper2Lib::PathsD solution = Clipper2Lib::Intersect(subject, clip, Clipper2Lib::FillRule::NonZero);

        if (solution.empty()) return std::vector<glm::vec2>();

        return fromClipperPath(solution[0]);
    }

} // namespace ClipperWrapper