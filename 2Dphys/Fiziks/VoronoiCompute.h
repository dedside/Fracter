#pragma once

#include "VoronoiFracture.h"
#include <glm/glm.hpp>
#include <vector>
#include <algorithm>
#include <cmath>
#include <limits>

namespace VoronoiCompute {

    // Simple brute-force Voronoi computation for bounded regions
    // For production, consider using jc_voronoi or similar library
    
    struct BoundingBox {
        glm::vec2 min;
        glm::vec2 max;
    };

    // Find the Voronoi cell vertices for a given site within bounds
    inline VoronoiCell computeCell(
        int siteIndex,
        const std::vector<glm::vec2>& sites,
        const BoundingBox& bounds,
        int resolution = 32
    ) {
        VoronoiCell cell;
        cell.site = sites[siteIndex];
        cell.siteIndex = siteIndex;
        
        // For each site, we find the perpendicular bisector with all other sites
        // The Voronoi cell is the intersection of all half-planes
        
        // We'll sample points around the site and keep those closest to it
        std::vector<glm::vec2> candidates;
        
        // Start with a large square around the site
        float searchRadius = glm::length(bounds.max - bounds.min);
        
        // Generate candidate points in a circle around the site
        for (int i = 0; i < resolution; i++) {
            float angle = (2.0f * 3.14159f * i) / resolution;
            glm::vec2 dir(std::cos(angle), std::sin(angle));
            
            // Binary search to find the edge of the Voronoi cell in this direction
            float minDist = 0.0f;
            float maxDist = searchRadius;
            
            for (int iter = 0; iter < 20; iter++) {
                float testDist = (minDist + maxDist) * 0.5f;
                glm::vec2 testPoint = cell.site + dir * testDist;
                
                // Check if this point is closest to our site
                bool isClosest = true;
                float distToSite = glm::length(testPoint - cell.site);
                
                for (int j = 0; j < sites.size(); j++) {
                    if (j == siteIndex) continue;
                    
                    float distToOther = glm::length(testPoint - sites[j]);
                    if (distToOther < distToSite - 0.001f) {
                        isClosest = false;
                        maxDist = testDist;
                        break;
                    }
                }
                
                if (isClosest) {
                    minDist = testDist;
                }
            }
            
            glm::vec2 edgePoint = cell.site + dir * minDist;
            
            // Clamp to bounds
            edgePoint.x = glm::clamp(edgePoint.x, bounds.min.x, bounds.max.x);
            edgePoint.y = glm::clamp(edgePoint.y, bounds.min.y, bounds.max.y);
            
            candidates.push_back(edgePoint);
        }
        
        // Sort points by angle to ensure CCW order
        auto angleFromSite = [&](const glm::vec2& p) {
            glm::vec2 diff = p - cell.site;
            return std::atan2(diff.y, diff.x);
        };
        
        std::sort(candidates.begin(), candidates.end(), 
            [&](const glm::vec2& a, const glm::vec2& b) {
                return angleFromSite(a) < angleFromSite(b);
            }
        );
        
        // Remove duplicate/very close points
        cell.vertices.clear();
        for (size_t i = 0; i < candidates.size(); i++) {
            if (cell.vertices.empty() || 
                glm::length(candidates[i] - cell.vertices.back()) > 0.01f) {
                cell.vertices.push_back(candidates[i]);
            }
        }
        
        // Ensure closure
        if (!cell.vertices.empty() && 
            glm::length(cell.vertices.front() - cell.vertices.back()) > 0.01f) {
            // Vertices are already sorted, no need to add first to end
        }
        
        return cell;
    }

    // Compute full Voronoi diagram
    inline VoronoiDiagram computeVoronoi(
        const std::vector<glm::vec2>& sites,
        const glm::vec2& boundsMin,
        const glm::vec2& boundsMax
    ) {
        VoronoiDiagram diagram;
        
        BoundingBox bounds;
        bounds.min = boundsMin;
        bounds.max = boundsMax;
        
        // Expand bounds slightly to avoid edge issues
        glm::vec2 expansion = (bounds.max - bounds.min) * 0.1f;
        bounds.min -= expansion;
        bounds.max += expansion;
        
        // Compute each cell
        for (int i = 0; i < sites.size(); i++) {
            VoronoiCell cell = computeCell(i, sites, bounds);
            if (cell.vertices.size() >= 3) {
                diagram.cells.push_back(cell);
            }
        }
        
        return diagram;
    }

} // namespace VoronoiCompute