#include "FractureSystem.h"
#include "EntityManager.h"
#include "PhysicsWorld.h"
#include "RigidBody.h"
#include "GeometryUtils.h"
#include "ClipperWrapper.h"
#include <iostream>
#include <cmath>
#include <algorithm>
#include <unordered_set>
#include <queue>

FractureSystem::FractureSystem(EntityManager* entityManager, PhysicsWorld* physicsWorld)
    : m_entityManager(entityManager)
    , m_physicsWorld(physicsWorld)
    , m_targetEntity(0)
    , m_impactPoint(0.0f)
    , m_impactDir(0.0f)
    , m_impactRadius(0.0f)
    , m_hasFracture(false)
    , m_dist(0.0f, 1.0f)
{
    std::random_device rd;
    m_rng.seed(rd());

    std::cout << "FractureSystem initialized (crack propagation system)" << std::endl;
}

FractureSystem::~FractureSystem() {
}

void FractureSystem::computeFracture(
    const glm::vec2& impactPointWorld,
    const glm::vec2& impactVectorWorld)
{
    clearFracture();

    float impactStrength = glm::length(impactVectorWorld);
    if (impactStrength < 0.01f) {
        return;
    }

    glm::vec2 impactDir = glm::normalize(impactVectorWorld);
    glm::vec2 impactStart = impactPointWorld - impactVectorWorld;

    std::cout << "\n=== Computing Fracture (PREVIEW) ===" << std::endl;
    std::cout << "Impact strength: " << impactStrength << std::endl;

    // Find target entity
    m_targetEntity = findTargetEntity(impactStart, impactPointWorld, impactDir);
    if (m_targetEntity == 0) {
        std::cout << "No valid target entity found" << std::endl;
        return;
    }

    RigidBody* body = m_physicsWorld->getRigidBody(m_targetEntity);
    if (!body || body->perimeterVertices.size() < 3) {
        std::cout << "Target entity has no valid body" << std::endl;
        return;
    }

    std::cout << "Target entity: " << m_targetEntity << std::endl;

    // Convert to local space
    glm::vec2 impactLocal = GeometryUtils::toLocalSpace(impactPointWorld, body->position, body->rotation);
    
    float cosR = std::cos(-body->rotation);
    float sinR = std::sin(-body->rotation);
    glm::vec2 impactDirLocal;
    impactDirLocal.x = impactDir.x * cosR - impactDir.y * sinR;
    impactDirLocal.y = impactDir.x * sinR + impactDir.y * cosR;

    m_impactPoint = impactLocal;
    m_impactDir = impactDirLocal;

    // Check distance to perimeter
    auto closest = findClosestPerimeterPoint(body->perimeterVertices, impactLocal);
    
    if (closest.distance > m_settings.impactDistMax) {
        std::cout << "Impact too far from edge (distance: " << closest.distance << ")" << std::endl;
        return;
    }

    // Calculate sizes
    float chipSize = impactStrength * m_settings.chipSizeToStrength;
    m_impactRadius = impactStrength * m_settings.impactStrengthToRadiusRatio;

    std::cout << "Chip size: " << chipSize << std::endl;
    std::cout << "Impact radius: " << m_impactRadius << std::endl;

    // Generate chip polygon (considering existing cracks)
    generateChipPolygon(
        body->perimeterVertices,
        body->crackVertices,
        body->crackIndices,
        closest.point,
        impactDirLocal,
        chipSize
    );

    if (m_chipPolygon.vertices.size() < 3) {
        std::cout << "Failed to generate valid chip polygon" << std::endl;
        return;
    }

    // Simulate chip subtraction to get modified perimeter
    std::vector<glm::vec2> modifiedPerimeter = ClipperWrapper::subtractPolygon(
        body->perimeterVertices,
        m_chipPolygon.vertices
    );

    if (modifiedPerimeter.size() < 3) {
        std::cout << "Chip would destroy body, cancelling" << std::endl;
        return;
    }

    // Generate cracks (stores in preview data, doesn't modify body)
    generateCracks(
        modifiedPerimeter,
        body->crackVertices,
        body->crackIndices,
        impactLocal,
        m_impactRadius,
        impactStrength
    );

    m_hasFracture = true;
    std::cout << "Fracture computed successfully!" << std::endl;
    std::cout << "Preview: " << m_previewCrackVertices.size() << " crack vertices, "
              << m_previewCrackIndices.size()/2 << " crack lines" << std::endl;
}

void FractureSystem::applyFracture() {
    if (!m_hasFracture || m_targetEntity == 0) {
        std::cout << "No fracture to apply" << std::endl;
        return;
    }

    RigidBody* body = m_physicsWorld->getRigidBody(m_targetEntity);
    if (!body) {
        clearFracture();
        return;
    }

    std::cout << "\n=== Applying Fracture (MODIFYING BODY) ===" << std::endl;

    // 1. Subtract chip from perimeter
    std::vector<glm::vec2> remainingVerts = ClipperWrapper::subtractPolygon(
        body->perimeterVertices,
        m_chipPolygon.vertices
    );

    if (remainingVerts.size() < 3) {
        std::cout << "ERROR: Body destroyed by chip" << std::endl;
        clearFracture();
        return;
    }

    body->perimeterVertices = remainingVerts;
    body->recenterVertices();

    std::cout << "Perimeter updated: " << body->perimeterVertices.size() << " vertices" << std::endl;

    // 2. Apply cracks from preview
    body->crackVertices = m_previewCrackVertices;
    body->crackIndices = m_previewCrackIndices;

    std::cout << "Cracks applied: " << body->crackVertices.size() << " vertices, "
              << body->crackIndices.size()/2 << " lines" << std::endl;

    // 3. Create chip entity
    Entity* chipEntity = m_entityManager->createEntity("Chip");

    std::vector<glm::vec2> worldChipVerts = GeometryUtils::toWorldSpace(
        m_chipPolygon.vertices,
        body->position,
        body->rotation
    );

    glm::vec2 centroid(0.0f);
    for (const auto& v : worldChipVerts) {
        centroid += v;
    }
    centroid /= (float)worldChipVerts.size();

    RigidBody chip;
    chip.position = centroid;
    chip.rotation = body->rotation;

    chip.perimeterVertices.clear();
    for (const auto& worldV : worldChipVerts) {
        chip.perimeterVertices.push_back(GeometryUtils::toLocalSpace(worldV, chip.position, chip.rotation));
    }

    float area = GeometryUtils::calculateArea(chip.perimeterVertices);
    chip.mass = glm::max(area * 1.0f, 0.1f);
    chip.momentOfInertia = chip.calculateMomentOfInertia(&chip);
    chip.restitution = body->restitution;
    chip.friction = body->friction;
    chip.color = body->color * 0.85f;
    chip.isStatic = false;
    chip.affectedByGravity = true;
    chip.velocity = body->velocity;
    chip.angularVelocity = body->angularVelocity;

    m_physicsWorld->addRigidBody(chipEntity->getID(), chip);

    // 4. Check if body needs splitting
    splitBodyIfDisconnected(body, m_targetEntity);

    std::cout << "Chip created successfully!" << std::endl;
    clearFracture();
}

void FractureSystem::clearFracture() {
    m_targetEntity = 0;
    m_impactPoint = glm::vec2(0.0f);
    m_impactDir = glm::vec2(0.0f);
    m_impactRadius = 0.0f;
    m_chipPolygon.vertices.clear();
    m_previewCrackVertices.clear();
    m_previewCrackIndices.clear();
    m_hasFracture = false;
}

// ============================================================================
// CHIP GENERATION
// ============================================================================

EntityID FractureSystem::findTargetEntity(
    const glm::vec2& impactStart,
    const glm::vec2& impactEnd,
    const glm::vec2& impactDir)
{
    const auto& bodies = m_physicsWorld->getRigidBodies();

    EntityID bestEntity = 0;
    float bestDistance = std::numeric_limits<float>::max();

    for (const auto& [entityID, body] : bodies) {
        if (body->isStatic) continue;
        if (body->perimeterVertices.size() < 3) continue;

        glm::vec2 toEntity = body->position - impactStart;
        float directionDot = glm::dot(glm::normalize(toEntity), impactDir);

        if (directionDot < 0.5f) continue;

        float distToImpact = glm::length(body->position - impactEnd);

        if (distToImpact < bestDistance) {
            bestDistance = distToImpact;
            bestEntity = entityID;
        }
    }

    return bestEntity;
}

FractureSystem::ClosestPointResult FractureSystem::findClosestPerimeterPoint(
    const std::vector<glm::vec2>& verts,
    const glm::vec2& point)
{
    ClosestPointResult result;
    result.distance = std::numeric_limits<float>::max();
    result.edgeIndex = 0;

    for (size_t i = 0; i < verts.size(); i++) {
        size_t j = (i + 1) % verts.size();

        glm::vec2 edgeStart = verts[i];
        glm::vec2 edgeEnd = verts[j];
        glm::vec2 edge = edgeEnd - edgeStart;

        float t = glm::dot(point - edgeStart, edge) / glm::dot(edge, edge);
        t = glm::clamp(t, 0.0f, 1.0f);

        glm::vec2 closest = edgeStart + edge * t;
        float dist = glm::length(closest - point);

        if (dist < result.distance) {
            result.distance = dist;
            result.point = closest;
            result.edgeIndex = static_cast<int>(i);
        }
    }

    return result;
}

void FractureSystem::generateChipPolygon(
    const std::vector<glm::vec2>& bodyVerts,
    const std::vector<glm::vec2>& existingCrackVerts,
    const std::vector<uint32_t>& existingCrackIndices,
    const glm::vec2& impactPoint,
    const glm::vec2& impactDir,
    float chipSize)
{
    m_chipPolygon.vertices.clear();

    int numVertices = m_settings.chipPolygonMin +
        (int)(m_dist(m_rng) * (m_settings.chipPolygonMax - m_settings.chipPolygonMin + 1));

    std::cout << "Generating chip with " << numVertices << " vertices" << std::endl;

    // Check for existing cracks in chip area
    std::vector<glm::vec2> snapPoints;
    
    // Add crack vertices within tolerance
    for (const auto& crackVert : existingCrackVerts) {
        float dist = glm::length(crackVert - impactPoint);
        if (dist <= chipSize + m_settings.chipVertexTolerance) {
            snapPoints.push_back(crackVert);
        }
    }

    // Add points along crack lines within chip area
    for (size_t i = 0; i + 1 < existingCrackIndices.size(); i += 2) {
        uint32_t idx1 = existingCrackIndices[i];
        uint32_t idx2 = existingCrackIndices[i + 1];
        
        if (idx1 >= existingCrackVerts.size() || idx2 >= existingCrackVerts.size()) continue;

        glm::vec2 v1 = existingCrackVerts[idx1];
        glm::vec2 v2 = existingCrackVerts[idx2];
        
        // Sample points along the crack line
        for (float t = 0.2f; t <= 0.8f; t += 0.2f) {
            glm::vec2 samplePoint = v1 + (v2 - v1) * t;
            float dist = glm::length(samplePoint - impactPoint);
            if (dist <= chipSize) {
                snapPoints.push_back(samplePoint);
            }
        }
    }

    std::cout << "Found " << snapPoints.size() << " snap points from existing cracks" << std::endl;

    // Generate chip vertices
    glm::vec2 perpDir(-impactDir.y, impactDir.x);
    std::vector<glm::vec2> chipVerts;

    for (int i = 0; i < numVertices; i++) {
        float angle = (2.0f * M_PI * i) / numVertices;
        float radiusVariation = 0.7f + m_dist(m_rng) * 0.6f;
        float radius = chipSize * radiusVariation;

        float alongImpact = std::cos(angle) * radius;
        float perpToImpact = std::sin(angle) * radius;

        glm::vec2 vert = impactPoint + impactDir * alongImpact + perpDir * perpToImpact;
        
        // Snap to nearby crack points
        bool snapped = false;
        for (const auto& snapPoint : snapPoints) {
            if (glm::length(vert - snapPoint) < m_settings.chipVertexTolerance) {
                vert = snapPoint;
                snapped = true;
                break;
            }
        }
        
        chipVerts.push_back(vert);
    }

    // Clip to body boundary
    m_chipPolygon.vertices = ClipperWrapper::intersectPolygons(chipVerts, bodyVerts);

    if (m_chipPolygon.vertices.size() >= 3) {
        m_chipPolygon.calculateCentroid();
        std::cout << "Chip polygon generated: " << m_chipPolygon.vertices.size() << " vertices" << std::endl;
    }
}

// ============================================================================
// CRACK GENERATION - Complete rewrite following spec
// ============================================================================

void FractureSystem::generateCracks(
    const std::vector<glm::vec2>& modifiedPerimeter,
    const std::vector<glm::vec2>& existingCrackVerts,
    const std::vector<uint32_t>& existingCrackIndices,
    const glm::vec2& impactPoint,
    float impactRadius,
    float impactStrength)
{
    m_previewCrackVertices.clear();
    m_previewCrackIndices.clear();

    std::cout << "\n--- Crack Generation ---" << std::endl;

    // Copy existing cracks to preview
    m_previewCrackVertices = existingCrackVerts;
    m_previewCrackIndices = existingCrackIndices;

    int initialCrackCount = existingCrackVerts.size();
    std::cout << "Starting with " << initialCrackCount << " existing crack vertices" << std::endl;

    // Calculate max segments based on impact strength
    int maxSegments = (int)(impactStrength * m_settings.impactStrengthToExtensionRatio);
    std::cout << "Max crack segments: " << maxSegments << " (strength=" << impactStrength 
              << " * ratio=" << m_settings.impactStrengthToExtensionRatio << ")" << std::endl;

    // Find existing crack vertices within impact radius
    std::vector<int> crackVertsInRadius = findCrackVerticesInRadius(
        m_previewCrackVertices,
        impactPoint,
        impactRadius
    );

    std::cout << "Found " << crackVertsInRadius.size() << " crack vertices in impact radius" << std::endl;

    // CASE 1: No existing cracks in radius - generate from perimeter vertices
    if (crackVertsInRadius.empty()) {
        std::cout << "No existing cracks in radius - generating from perimeter" << std::endl;
        
        for (const auto& perimVertex : modifiedPerimeter) {
            float dist = glm::length(perimVertex - impactPoint);
            if (dist <= impactRadius) {
                // Direction: away from impact point
                glm::vec2 direction = glm::normalize(perimVertex - impactPoint);
                
                // Propagate crack
                propagateCrack(
                    perimVertex,
                    direction,
                    impactPoint,
                    impactRadius,
                    maxSegments,
                    true  // Is perimeter vertex
                );
            }
        }
    }
    // CASE 2: Extend existing cracks
    else {
        std::cout << "Extending existing cracks within radius" << std::endl;
        
        for (int vertIdx : crackVertsInRadius) {
            glm::vec2 crackVert = m_previewCrackVertices[vertIdx];
            
            // Find all vertices connected to this one
            std::vector<glm::vec2> connectedVerts;
            
            for (size_t i = 0; i + 1 < m_previewCrackIndices.size(); i += 2) {
                uint32_t idx1 = m_previewCrackIndices[i];
                uint32_t idx2 = m_previewCrackIndices[i + 1];
                
                if (idx1 == vertIdx && idx2 < m_previewCrackVertices.size()) {
                    connectedVerts.push_back(m_previewCrackVertices[idx2]);
                }
                else if (idx2 == vertIdx && idx1 < m_previewCrackVertices.size()) {
                    connectedVerts.push_back(m_previewCrackVertices[idx1]);
                }
            }
            
            // Determine if this is a perimeter vertex
            bool isPerimeter = false;
            for (const auto& pv : modifiedPerimeter) {
                if (glm::length(pv - crackVert) < 0.01f) {
                    isPerimeter = true;
                    break;
                }
            }
            
            // Calculate propagation direction
            glm::vec2 direction;
            if (!connectedVerts.empty()) {
                // Average direction away from connected vertices
                direction = glm::vec2(0.0f);
                for (const auto& cv : connectedVerts) {
                    direction += (crackVert - cv);
                }
                direction = glm::normalize(direction);
            } else {
                // Default: away from impact
                direction = glm::normalize(crackVert - impactPoint);
            }
            
            propagateCrack(
                crackVert,
                direction,
                impactPoint,
                impactRadius,
                maxSegments,
                isPerimeter
            );
        }
    }

    std::cout << "Crack generation complete: " << m_previewCrackVertices.size() << " total vertices ("
              << (m_previewCrackVertices.size() - initialCrackCount) << " new)" << std::endl;
}

void FractureSystem::propagateCrack(
    const glm::vec2& startVert,
    const glm::vec2& initialDirection,
    const glm::vec2& impactPoint,
    float impactRadius,
    int maxSegments,
    bool isPerimeterVertex)
{
    glm::vec2 currentPos = startVert;
    glm::vec2 currentDir = initialDirection;
    
    // Find or add starting vertex
    int startVertexIndex = -1;
    for (size_t i = 0; i < m_previewCrackVertices.size(); i++) {
        if (glm::length(m_previewCrackVertices[i] - startVert) < 0.01f) {
            startVertexIndex = i;
            break;
        }
    }
    
    if (startVertexIndex == -1) {
        m_previewCrackVertices.push_back(startVert);
        startVertexIndex = m_previewCrackVertices.size() - 1;
    }

    int prevVertexIndex = startVertexIndex;
    
    for (int segment = 0; segment < maxSegments; segment++) {
        float distToImpact = glm::length(currentPos - impactPoint);
        
        // Can't propagate beyond 2x impact radius
        if (distToImpact > impactRadius * 2.0f) {
            break;
        }
        
        // Roll for extension based on distance falloff
        float extensionProb = getExtensionProbability(distToImpact, impactRadius);
        if (m_dist(m_rng) > extensionProb) {
            break;  // Failed to extend
        }
        
        // Add randomness to direction (±~15 degrees)
        float angleDeviation = (m_dist(m_rng) - 0.5f) * 0.5f;
        float angle = std::atan2(currentDir.y, currentDir.x) + angleDeviation;
        currentDir = glm::vec2(std::cos(angle), std::sin(angle));
        
        // Calculate next position
        glm::vec2 nextPos = currentPos + currentDir * m_settings.crackSegmentLength;
        
        // Verify vertex is inside body
        RigidBody* body = m_physicsWorld->getRigidBody(m_targetEntity);
        if (!body || !isVertexInsideBody(nextPos, body->perimeterVertices)) {
            break;  // Would exit body
        }
        
        // Add new crack vertex
        m_previewCrackVertices.push_back(nextPos);
        int newVertexIndex = m_previewCrackVertices.size() - 1;
        
        // Add crack line (pair of indices)
        m_previewCrackIndices.push_back(prevVertexIndex);
        m_previewCrackIndices.push_back(newVertexIndex);
        
        // Roll for branching (only for non-perimeter vertices after first segment)
        if (!isPerimeterVertex && segment > 0) {
            if (m_dist(m_rng) < m_settings.crackBranchChance) {
                // Create a branch at ±60 degrees
                float branchAngle = angle + (m_dist(m_rng) < 0.5f ? M_PI/3 : -M_PI/3);
                glm::vec2 branchDir = glm::vec2(std::cos(branchAngle), std::sin(branchAngle));
                
                // Recursively propagate branch with reduced segments
                propagateCrack(
                    currentPos,
                    branchDir,
                    impactPoint,
                    impactRadius,
                    maxSegments - segment - 1,
                    false  // Branch is never a perimeter vertex
                );
            }
        }
        
        currentPos = nextPos;
        prevVertexIndex = newVertexIndex;
    }
}

bool FractureSystem::isVertexInsideBody(const glm::vec2& vertex, const std::vector<glm::vec2>& perimeterVerts) const {
    return pointInPolygon(vertex, perimeterVerts);
}

std::vector<int> FractureSystem::findCrackVerticesInRadius(
    const std::vector<glm::vec2>& crackVerts,
    const glm::vec2& center,
    float radius) const
{
    std::vector<int> result;
    
    for (size_t i = 0; i < crackVerts.size(); i++) {
        float dist = glm::length(crackVerts[i] - center);
        if (dist <= radius) {
            result.push_back(i);
        }
    }
    
    return result;
}

float FractureSystem::distanceToImpact(const glm::vec2& vertex, const glm::vec2& impactPoint) const {
    return glm::length(vertex - impactPoint);
}

float FractureSystem::getExtensionProbability(float distance, float impactRadius) const {
    // Base chance to extend/generate
    float baseChance = m_settings.crackGenerationChance;
    
    // Apply distance falloff: probability decreases with distance from impact
    // At impact center (dist=0): full chance
    // At 2x radius (dist=2*impactRadius): reduced by falloff amount
    float normalizedDist = distance / (impactRadius * 2.0f);  // 0 at center, 1 at 2x radius
    float falloff = 1.0f - (normalizedDist * m_settings.crackDistanceFalloff);
    falloff = glm::max(falloff, 0.0f);
    
    return baseChance * falloff;
}

// ============================================================================
// BODY SPLITTING
// ============================================================================

void FractureSystem::splitBodyIfDisconnected(RigidBody* body, EntityID originalEntityID) {
    std::cout << "\n--- Checking for body splits ---" << std::endl;
    
    // Build connectivity graph
    ConnectivityGraph graph = buildConnectivityGraph(
        body->perimeterVertices,
        body->crackVertices,
        body->crackIndices
    );
    
    int totalVertices = body->perimeterVertices.size();
    
    // Find connected components
    std::vector<std::vector<int>> components = findConnectedComponents(graph, totalVertices);
    
    std::cout << "Found " << components.size() << " connected components" << std::endl;
    
    if (components.size() <= 1) {
        std::cout << "Body is still connected, no split needed" << std::endl;
        return;
    }
    
    std::cout << "Body split into " << components.size() << " pieces!" << std::endl;
    
    // Keep the largest component in the original body
    size_t largestIdx = 0;
    for (size_t i = 1; i < components.size(); i++) {
        if (components[i].size() > components[largestIdx].size()) {
            largestIdx = i;
        }
    }
    
    // Extract geometry for each component
    for (size_t i = 0; i < components.size(); i++) {
        std::vector<glm::vec2> newPerimeter;
        std::vector<glm::vec2> newCracks;
        std::vector<uint32_t> newCrackIndices;
        
        extractComponentGeometry(
            components[i],
            body->perimeterVertices,
            newPerimeter,
            newCracks,
            newCrackIndices
        );
        
        if (newPerimeter.size() < 3) continue;
        
        if (i == largestIdx) {
            // Update original body
            body->perimeterVertices = newPerimeter;
            body->crackVertices = newCracks;
            body->crackIndices = newCrackIndices;
            body->recenterVertices();
            
            float area = GeometryUtils::calculateArea(body->perimeterVertices);
            body->mass = glm::max(area * 1.0f, 0.1f);
            body->momentOfInertia = body->calculateMomentOfInertia(body);
            
            std::cout << "Updated original body (component " << i << ")" << std::endl;
        } else {
            // Create new body for this component
            Entity* newEntity = m_entityManager->createEntity("Split");
            
            RigidBody newBody;
            newBody.perimeterVertices = newPerimeter;
            newBody.crackVertices = newCracks;
            newBody.crackIndices = newCrackIndices;
            newBody.position = body->position;
            newBody.rotation = body->rotation;
            newBody.velocity = body->velocity;
            newBody.angularVelocity = body->angularVelocity;
            newBody.restitution = body->restitution;
            newBody.friction = body->friction;
            newBody.color = body->color * 0.9f;
            newBody.isStatic = false;
            newBody.affectedByGravity = true;
            
            newBody.recenterVertices();
            
            float area = GeometryUtils::calculateArea(newBody.perimeterVertices);
            newBody.mass = glm::max(area * 1.0f, 0.1f);
            newBody.momentOfInertia = newBody.calculateMomentOfInertia(&newBody);
            
            m_physicsWorld->addRigidBody(newEntity->getID(), newBody);
            
            std::cout << "Created new split body (component " << i << ")" << std::endl;
        }
    }
}

FractureSystem::ConnectivityGraph FractureSystem::buildConnectivityGraph(
    const std::vector<glm::vec2>& perimeterVerts,
    const std::vector<glm::vec2>& crackVerts,
    const std::vector<uint32_t>& crackIndices)
{
    ConnectivityGraph graph;
    
    // Perimeter forms a cycle
    for (size_t i = 0; i < perimeterVerts.size(); i++) {
        size_t j = (i + 1) % perimeterVerts.size();
        graph.adjacency[i].push_back(j);
        graph.adjacency[j].push_back(i);
    }
    
    // Cracks can split the perimeter
    // If both endpoints of a crack are on the perimeter, it divides the body
    for (size_t i = 0; i + 1 < crackIndices.size(); i += 2) {
        uint32_t idx1 = crackIndices[i];
        uint32_t idx2 = crackIndices[i + 1];
        
        if (idx1 >= crackVerts.size() || idx2 >= crackVerts.size()) continue;
        
        glm::vec2 v1 = crackVerts[idx1];
        glm::vec2 v2 = crackVerts[idx2];
        
        // Find matching perimeter vertices
        int perim1 = -1, perim2 = -1;
        
        for (size_t p = 0; p < perimeterVerts.size(); p++) {
            if (glm::length(perimeterVerts[p] - v1) < 0.01f) {
                perim1 = p;
            }
            if (glm::length(perimeterVerts[p] - v2) < 0.01f) {
                perim2 = p;
            }
        }
        
        // If both endpoints on perimeter, this crack can split the body
        if (perim1 != -1 && perim2 != -1) {
            std::cout << "Crack connects perimeter vertices " << perim1 << " and " << perim2 << std::endl;
            // This creates an alternate path - splitting logic would need full implementation
        }
    }
    
    return graph;
}

std::vector<std::vector<int>> FractureSystem::findConnectedComponents(
    const ConnectivityGraph& graph,
    int totalVertices)
{
    std::vector<std::vector<int>> components;
    std::unordered_set<int> visited;
    
    for (int start = 0; start < totalVertices; start++) {
        if (visited.count(start)) continue;
        
        // BFS to find component
        std::vector<int> component;
        std::queue<int> q;
        q.push(start);
        visited.insert(start);
        
        while (!q.empty()) {
            int v = q.front();
            q.pop();
            component.push_back(v);
            
            auto it = graph.adjacency.find(v);
            if (it != graph.adjacency.end()) {
                for (int neighbor : it->second) {
                    if (!visited.count(neighbor)) {
                        visited.insert(neighbor);
                        q.push(neighbor);
                    }
                }
            }
        }
        
        components.push_back(component);
    }
    
    return components;
}

void FractureSystem::extractComponentGeometry(
    const std::vector<int>& component,
    const std::vector<glm::vec2>& allPerimeterVerts,
    std::vector<glm::vec2>& outPerimeter,
    std::vector<glm::vec2>& outCracks,
    std::vector<uint32_t>& outCrackIndices)
{
    // Simple extraction - copy perimeter vertices in component
    for (int idx : component) {
        if (idx >= 0 && idx < (int)allPerimeterVerts.size()) {
            outPerimeter.push_back(allPerimeterVerts[idx]);
        }
    }
    
    // Ensure CCW order
    GeometryUtils::ensureCCW(outPerimeter);
    
    // TODO: Extract relevant cracks for this component
    // For now, clear cracks (they would need remapping)
    outCracks.clear();
    outCrackIndices.clear();
}

// ============================================================================
// HELPERS
// ============================================================================

bool FractureSystem::pointInPolygon(const glm::vec2& p, const std::vector<glm::vec2>& poly) const {
    bool inside = false;
    size_t n = poly.size();

    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        if (((poly[i].y > p.y) != (poly[j].y > p.y)) &&
            (p.x < (poly[j].x - poly[i].x) * (p.y - poly[i].y) /
                (poly[j].y - poly[i].y) + poly[i].x)) {
            inside = !inside;
        }
    }

    return inside;
}