#pragma once

#include <glm/glm.hpp>
#include <vector>
#include <random>

// Forward declarations
class RigidBody;

// ============================================================================
// Impact Analysis
// ============================================================================

struct ImpactData {
    glm::vec2 point;           // Impact location in local space
    glm::vec2 direction;       // Normalized impact direction
    float energy;              // Kinetic energy of impact
    RigidBody* body;           // Target body
};

struct FractureParams {
    int siteCount;             // Number of Voronoi sites
    float radius;              // Primary fracture zone radius
    float directionBias;       // 0-1, how directional vs radial
    float densityFalloff;      // Site density decay from impact
};

// ============================================================================
// Voronoi Structures
// ============================================================================

struct VoronoiCell {
    std::vector<glm::vec2> vertices;  // CCW winding
    glm::vec2 site;                    // Original site position
    int siteIndex;                     // Index of the site
};

struct VoronoiDiagram {
    std::vector<VoronoiCell> cells;
    std::vector<std::pair<int, int>> edges; // Cell adjacency
};

// ============================================================================
// Fracture Analysis Functions
// ============================================================================

namespace VoronoiFracture {

    // Analyze impact and determine fracture parameters
    inline FractureParams analyzeImpact(const ImpactData& impact) {
        FractureParams params;
        
        // Scale site count with impact energy (4-20 sites)
        params.siteCount = (int)(1 + impact.energy * 10);
        params.siteCount = glm::clamp(params.siteCount, 4, 20);
        
        // Fracture radius based on impact energy (30-70% of body)
        params.radius = 0.3f + impact.energy * 0.4f;
        
        // Higher energy = more directional fracture (0-90%)
        params.directionBias = glm::clamp(impact.energy * 0.7f, 0.0f, 0.9f);
        
        // Exponential falloff for site density
        params.densityFalloff = 2.0f;
        
        return params;
    }

    // Random float in range
    inline float randomFloat(float min, float max) {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        std::uniform_real_distribution<float> dis(min, max);
        return dis(gen);
    }

    // Calculate bounding radius of a polygon
    inline float calculateBoundingRadius(const std::vector<glm::vec2>& vertices) {
        float maxDistSq = 0.0f;
        for (const auto& v : vertices) {
            float distSq = glm::dot(v, v);
            if (distSq > maxDistSq) {
                maxDistSq = distSq;
            }
        }
        return std::sqrt(maxDistSq);
    }

    // Generate Voronoi sites with impact-aware distribution
    inline std::vector<glm::vec2> generateFractureSites(
        const glm::vec2& impactPoint,
        const glm::vec2& impactDir,
        const FractureParams& params,
        const std::vector<glm::vec2>& polygonVerts
    ) {
        std::vector<glm::vec2> sites;
        
        // Calculate actual radius based on body size
        float bodyRadius = calculateBoundingRadius(polygonVerts);
        float actualRadius = bodyRadius * params.radius;
        
        // 1. Primary site at impact
        sites.push_back(impactPoint);
        
        // 2. Directional sites (create main crack line)
        int directionalSites = (int)(params.siteCount * params.directionBias);
        glm::vec2 perpDir(-impactDir.y, impactDir.x);
        
        for (int i = 0; i < directionalSites; i++) {
            float alongCrack = randomFloat(0.2f, 1.0f) * actualRadius;
            float perpOffset = randomFloat(-0.3f, 0.3f) * actualRadius;
            
            glm::vec2 site = impactPoint + 
                            impactDir * alongCrack + 
                            perpDir * perpOffset;
            
            sites.push_back(site);
        }
        
        // 3. Radial sites (create branching cracks)
        int radialSites = params.siteCount - directionalSites;
        
        for (int i = 0; i < radialSites; i++) {
            float angle = randomFloat(0, 2.0f * 3.14159f);
            float distance = randomFloat(0, actualRadius);
            
            // Apply density falloff (denser near impact)
            distance = std::pow(distance / actualRadius, 
                               1.0f / params.densityFalloff) * actualRadius;
            
            glm::vec2 site = impactPoint + 
                            glm::vec2(std::cos(angle), std::sin(angle)) * distance;
            
            sites.push_back(site);
        }
        
        // 4. Add polygon centroid (ensures stable center piece)
        glm::vec2 centroid(0.0f);
        for (const auto& v : polygonVerts) {
            centroid += v;
        }
        centroid /= static_cast<float>(polygonVerts.size());
        sites.push_back(centroid);
        
        return sites;
    }

} // namespace VoronoiFracture