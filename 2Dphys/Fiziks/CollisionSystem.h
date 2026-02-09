#pragma once

class PhysicsWorld;

class CollisionSystem {
public:
    CollisionSystem(PhysicsWorld* physicsWorld) : m_physicsWorld(physicsWorld) {}
    ~CollisionSystem() = default;

    void detectCollisions() {
        // Stub - collision detection will be implemented later
    }

    void solveCollisions(float deltaTime) {
        // Stub - collision solving will be implemented later
        // For now, just do simple position integration
        auto& bodies = m_physicsWorld->getRigidBodies();
        for (auto& [entityID, body] : bodies) {
            if (!body->isStatic) {
                body->position += body->velocity * deltaTime;
                body->rotation += body->angularVelocity * deltaTime;
            }
        }
    }

private:
    PhysicsWorld* m_physicsWorld;
};