#pragma once

#include "Entity.h"
#include "RigidBody.h"
#include <unordered_map>
#include <memory>
#include <vector>
#include <glm/glm.hpp>

#define M_PI 3.14159265358979323846

// Forward declarations
class TerrainManager;
class CollisionSystem;

class PhysicsWorld {
public:
    PhysicsWorld();
    ~PhysicsWorld();

    // Rigid body management
    void addRigidBody(EntityID entityID, const RigidBody& body);
    RigidBody* getRigidBody(EntityID entityID);
    void removeRigidBody(EntityID entityID);
    const std::unordered_map<EntityID, std::unique_ptr<RigidBody>>& getRigidBodies() const;

    // Non-const accessor for direct body modification (needed for destruction system)
    std::unordered_map<EntityID, std::unique_ptr<RigidBody>>& getRigidBodiesMutable() {
        return m_rigidBodies;
    }

    // Get all entity IDs
    std::vector<EntityID> getEntityIDs() const;

    // Simulation
    void update(float deltaTime);

    // Forces and impulses
    void applyImpulse(EntityID entityID, const glm::vec2& impulse, const glm::vec2& worldPoint);
    void applyForce(EntityID entityID, const glm::vec2& force);

    // Gravity
    void setGravity(const glm::vec2& gravity);
    glm::vec2 getGravity() const;

    // Terrain management
    void setTerrainManager(TerrainManager* terrainManager);
    TerrainManager* getTerrainManager() const { return m_terrainManager; }

    // Collision system access
    CollisionSystem* getCollisionSystem() { return m_collisionSystem.get(); }

    // Settings
    void setDamping(float linearDamping, float angularDamping);
    void enableCollisions(bool enable) { m_collisionsEnabled = enable; }
    void enableTerrainCollisions(bool enable) { m_terrainCollisionsEnabled = enable; }

private:
    // Simulation substeps
    void integrateVelocities(float deltaTime);
    void integratePositions(float deltaTime);
    void handleTerrainCollisions();

    // Rigid bodies
    std::unordered_map<EntityID, std::unique_ptr<RigidBody>> m_rigidBodies;

    // Physics parameters
    glm::vec2 m_gravity;
    float m_linearDamping;
    float m_angularDamping;

    // External systems
    TerrainManager* m_terrainManager;
    std::unique_ptr<CollisionSystem> m_collisionSystem;

    // Settings
    bool m_collisionsEnabled;
    bool m_terrainCollisionsEnabled;
};