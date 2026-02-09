#include "PhysicsWorld.h"
#include "CollisionSystem.h"
#include "CollisionDetection.h"
#include "TerrainManager.h"
#include <iostream>

PhysicsWorld::PhysicsWorld()
    : m_gravity(0.0f, -9.81f)
    , m_linearDamping(0.995f)
    , m_angularDamping(0.98f)
    , m_terrainManager(nullptr)
    , m_collisionSystem(nullptr)
    , m_collisionsEnabled(true)
    , m_terrainCollisionsEnabled(true)
{
    // Create collision system
    m_collisionSystem = std::make_unique<CollisionSystem>(this);

    std::cout << "PhysicsWorld initialized with gravity ("
        << m_gravity.x << ", " << m_gravity.y << ")" << std::endl;
}

PhysicsWorld::~PhysicsWorld() {
    std::cout << "PhysicsWorld destroyed" << std::endl;
}

// ============================================================================
// Rigid Body Management
// ============================================================================

void PhysicsWorld::addRigidBody(EntityID entityID, const RigidBody& body) {
    m_rigidBodies[entityID] = std::make_unique<RigidBody>(body);

    std::cout << "Added rigid body for entity " << entityID
        << " (vertices: " << body.perimeterVertices.size()
        << ", mass: " << body.mass << ")" << std::endl;
}

RigidBody* PhysicsWorld::getRigidBody(EntityID entityID) {
    auto it = m_rigidBodies.find(entityID);
    return (it != m_rigidBodies.end()) ? it->second.get() : nullptr;
}

void PhysicsWorld::removeRigidBody(EntityID entityID) {
    auto it = m_rigidBodies.find(entityID);
    if (it != m_rigidBodies.end()) {
        std::cout << "Removed rigid body for entity " << entityID << std::endl;
        m_rigidBodies.erase(it);
    }
}

const std::unordered_map<EntityID, std::unique_ptr<RigidBody>>&
PhysicsWorld::getRigidBodies() const {
    return m_rigidBodies;
}

std::vector<EntityID> PhysicsWorld::getEntityIDs() const {
    std::vector<EntityID> entities;
    entities.reserve(m_rigidBodies.size());
    for (const auto& [entityID, body] : m_rigidBodies) {
        entities.push_back(entityID);
    }
    return entities;
}

// ============================================================================
// Simulation
// ============================================================================

void PhysicsWorld::update(float deltaTime) {
    if (m_rigidBodies.empty()) return;

    // Step 1: Integrate velocities (apply forces and gravity)
    integrateVelocities(deltaTime);

    // Step 2: Detect and solve collisions
    if (m_collisionsEnabled && m_collisionSystem) {
        m_collisionSystem->detectCollisions();
        m_collisionSystem->solveCollisions(deltaTime);
    }
    else {
        // If collisions disabled, just integrate positions directly
        integratePositions(deltaTime);
    }

    // Step 3: Handle terrain collisions
    if (m_terrainCollisionsEnabled && m_terrainManager) {
        handleTerrainCollisions();
    }
}

void PhysicsWorld::integrateVelocities(float deltaTime) {
    for (auto& [entityID, body] : m_rigidBodies) {
        if (body->isStatic) continue;

        // Apply gravity
        if (body->affectedByGravity) {
            body->velocity += m_gravity * deltaTime;
        }

        // Apply damping (air resistance / friction)
        body->velocity *= m_linearDamping;
        body->angularVelocity *= m_angularDamping;
    }
}

void PhysicsWorld::integratePositions(float deltaTime) {
    for (auto& [entityID, body] : m_rigidBodies) {
        if (body->isStatic) continue;

        // Update position and rotation
        body->position += body->velocity * deltaTime;
        body->rotation += body->angularVelocity * deltaTime;

        // Normalize rotation to [-PI, PI]
        while (body->rotation > M_PI) body->rotation -= 2.0f * M_PI;
        while (body->rotation < -M_PI) body->rotation += 2.0f * M_PI;
    }
}

void PhysicsWorld::handleTerrainCollisions() {
    const auto& terrainPieces = m_terrainManager->getTerrainPieces();

    for (auto& [entityID, body] : m_rigidBodies) {
        if (body->isStatic) continue;

        // Check collision with each terrain piece
        for (const auto& terrain : terrainPieces) {
            CollisionInfo collision = CollisionDetection::checkTerrainCollision(
                body.get(),
                terrain
            );

            if (collision.hasCollision) {
                CollisionDetection::resolveCollision(body.get(), collision);
            }
        }
    }
}

// ============================================================================
// Forces and Impulses
// ============================================================================

void PhysicsWorld::applyImpulse(
    EntityID entityID,
    const glm::vec2& impulse,
    const glm::vec2& worldPoint
) {
    RigidBody* body = getRigidBody(entityID);
    if (!body || body->isStatic) return;

    // Apply linear impulse
    // impulse = mass * deltaVelocity
    // deltaVelocity = impulse / mass
    body->velocity += impulse / body->mass;

    // Apply angular impulse
    // Calculate torque from the impulse applied at worldPoint
    glm::vec2 r = worldPoint - body->position;  // Vector from center to point
    float crossProduct = r.x * impulse.y - r.y * impulse.x;  // 2D cross product (torque)

    // Use moment of inertia, with fallback
    float momentOfInertia = body->momentOfInertia;
    if (momentOfInertia < 0.0001f) {
        momentOfInertia = body->mass * 0.5f;  // Simple approximation
    }

    body->angularVelocity += crossProduct / momentOfInertia;

    std::cout << "Applied impulse (" << impulse.x << ", " << impulse.y
        << ") to entity " << entityID << std::endl;
}

void PhysicsWorld::applyForce(EntityID entityID, const glm::vec2& force) {
    RigidBody* body = getRigidBody(entityID);
    if (!body || body->isStatic) return;

    // Force = mass * acceleration
    // acceleration = force / mass
    // Note: This applies the force for one frame, so we don't need deltaTime here
    // The velocity integration in update() will handle the time step
    body->velocity += force / body->mass;
}

// ============================================================================
// Settings
// ============================================================================

void PhysicsWorld::setGravity(const glm::vec2& gravity) {
    m_gravity = gravity;
    std::cout << "Gravity set to (" << gravity.x << ", " << gravity.y << ")" << std::endl;
}

glm::vec2 PhysicsWorld::getGravity() const {
    return m_gravity;
}

void PhysicsWorld::setDamping(float linearDamping, float angularDamping) {
    m_linearDamping = linearDamping;
    m_angularDamping = angularDamping;

    std::cout << "Damping set to linear=" << linearDamping
        << ", angular=" << angularDamping << std::endl;
}

void PhysicsWorld::setTerrainManager(TerrainManager* terrainManager) {
    m_terrainManager = terrainManager;

    if (terrainManager) {
        std::cout << "TerrainManager connected to PhysicsWorld" << std::endl;
    }
}