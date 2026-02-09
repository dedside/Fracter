#pragma once

#include <glm/glm.hpp>
#include <vector>
#include <random>
#include <queue>
#include <unordered_set>
#include <unordered_map>
#include "Entity.h"

class EntityManager;
class PhysicsWorld;
class RigidBody;

// Represents a chip polygon that will be cut out
struct ChipPolygon {
    std::vector<glm::vec2> vertices;
    glm::vec2 centroid;

    void calculateCentroid() {
        if (vertices.empty()) {
            centroid = glm::vec2(0.0f);
            return;
        }
        centroid = glm::vec2(0.0f);
        for (const auto& v : vertices) {
            centroid += v;
        }
        centroid /= static_cast<float>(vertices.size());
    }
};

// Settings for fracture behavior
struct FractureSettings {
    // Chip settings
    int chipPolygonMin = 5;
    int chipPolygonMax = 8;
    float chipSizeToStrength = 0.3f;
    float impactDistMax = 0.5f;
    float impactStrengthToRadiusRatio = 0.3f;

    // Crack generation settings
    float impactStrengthToExtensionRatio = 1.3f;  // Max segments = impactStrength * ratio
    float crackSegmentLength = 0.3f;              // Length of each crack segment
    float crackGenerationChance = 0.8f;           // Base chance to generate/extend crack
    float crackDistanceFalloff = 0.5f;            // How quickly generation chance decreases (0-1)
    float crackBranchChance = 0.3f;               // Chance to branch at non-perimeter vertices
    float chipVertexTolerance = 0.1f;             // Distance to snap chip vertices to crack vertices
};

class FractureSystem {
public:
    FractureSystem(EntityManager* entityManager, PhysicsWorld* physicsWorld);
    ~FractureSystem();

    // Compute fracture pattern at impact point (PREVIEW - does not modify body)
    void computeFracture(
        const glm::vec2& impactPointWorld,
        const glm::vec2& impactVectorWorld
    );

    // Apply the computed fracture to the body (MODIFIES BODY)
    void applyFracture();

    // Clear current computation
    void clearFracture();

    // Query computed data for visualization
    bool hasFracture() const { return m_hasFracture; }
    const ChipPolygon& getChipPolygon() const { return m_chipPolygon; }
    float getImpactRadius() const { return m_impactRadius; }
    glm::vec2 getImpactPoint() const { return m_impactPoint; }
    EntityID getTargetEntity() const { return m_targetEntity; }

    // Get preview crack data (stored as vertices + indices for rendering)
    const std::vector<glm::vec2>& getPreviewCrackVertices() const { return m_previewCrackVertices; }
    const std::vector<uint32_t>& getPreviewCrackIndices() const { return m_previewCrackIndices; }

    FractureSettings& getSettings() { return m_settings; }
    const FractureSettings& getSettings() const { return m_settings; }

private:
    // === CHIP GENERATION ===
    EntityID findTargetEntity(const glm::vec2& impactStart, const glm::vec2& impactEnd, const glm::vec2& impactDir);

    struct ClosestPointResult {
        int edgeIndex;
        glm::vec2 point;
        float distance;
    };
    ClosestPointResult findClosestPerimeterPoint(const std::vector<glm::vec2>& verts, const glm::vec2& point);

    void generateChipPolygon(
        const std::vector<glm::vec2>& bodyVerts,
        const std::vector<glm::vec2>& existingCrackVerts,
        const std::vector<uint32_t>& existingCrackIndices,
        const glm::vec2& impactPoint,
        const glm::vec2& impactDir,
        float chipSize
    );

    // === CRACK GENERATION ===
    void generateCracks(
        const std::vector<glm::vec2>& modifiedPerimeter,
        const std::vector<glm::vec2>& existingCrackVerts,
        const std::vector<uint32_t>& existingCrackIndices,
        const glm::vec2& impactPoint,
        float impactRadius,
        float impactStrength
    );

    // Propagate a crack from a starting vertex
    void propagateCrack(
        const glm::vec2& startVert,
        const glm::vec2& initialDirection,
        const glm::vec2& impactPoint,
        float impactRadius,
        int maxSegments,
        bool isPerimeterVertex
    );

    // Check if a crack vertex would be valid (inside body)
    bool isVertexInsideBody(const glm::vec2& vertex, const std::vector<glm::vec2>& perimeterVerts) const;

    // Find existing crack vertices within impact radius
    std::vector<int> findCrackVerticesInRadius(
        const std::vector<glm::vec2>& crackVerts,
        const glm::vec2& center,
        float radius
    ) const;

    // === BODY SPLITTING ===
    void splitBodyIfDisconnected(RigidBody* body, EntityID originalEntityID);

    // Build connectivity graph from perimeter + cracks
    struct ConnectivityGraph {
        std::unordered_map<int, std::vector<int>> adjacency;
    };
    ConnectivityGraph buildConnectivityGraph(
        const std::vector<glm::vec2>& perimeterVerts,
        const std::vector<glm::vec2>& crackVerts,
        const std::vector<uint32_t>& crackIndices
    );

    // Find connected components
    std::vector<std::vector<int>> findConnectedComponents(const ConnectivityGraph& graph, int totalVertices);

    // Extract geometry for a component
    void extractComponentGeometry(
        const std::vector<int>& component,
        const std::vector<glm::vec2>& allPerimeterVerts,
        std::vector<glm::vec2>& outPerimeter,
        std::vector<glm::vec2>& outCracks,
        std::vector<uint32_t>& outCrackIndices
    );

    // === HELPERS ===
    bool pointInPolygon(const glm::vec2& p, const std::vector<glm::vec2>& poly) const;
    float distanceToImpact(const glm::vec2& vertex, const glm::vec2& impactPoint) const;
    float getExtensionProbability(float distance, float impactRadius) const;

    EntityManager* m_entityManager;
    PhysicsWorld* m_physicsWorld;

    // Preview state (does NOT modify body)
    EntityID m_targetEntity;
    glm::vec2 m_impactPoint;        // Local space
    glm::vec2 m_impactDir;          // Local space
    float m_impactRadius;
    ChipPolygon m_chipPolygon;      // Local space

    // Preview crack data (local space, separate from body)
    std::vector<glm::vec2> m_previewCrackVertices;
    std::vector<uint32_t> m_previewCrackIndices;

    bool m_hasFracture;

    FractureSettings m_settings;

    // RNG
    std::mt19937 m_rng;
    std::uniform_real_distribution<float> m_dist;
};