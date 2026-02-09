#pragma once

#include <glm/glm.hpp>

class EntityManager;
class PhysicsWorld;

namespace RigidBodyFactory {

    // Create a rectangular rigid body
    void createRectangle(
        EntityManager* entityManager,
        PhysicsWorld* physicsWorld,
        const glm::vec2& position,
        float width,
        float height,
        const glm::vec4& color = glm::vec4(0.7f, 0.7f, 0.7f, 1.0f),
        bool isStatic = false
    );

    // Create a random polygonal rigid body
    void createRandomPolygon(
        EntityManager* entityManager,
        PhysicsWorld* physicsWorld,
        const glm::vec2& position,
        float radius,
        int vertexCount = 6,
        const glm::vec4& color = glm::vec4(0.7f, 0.7f, 0.7f, 1.0f)
    );

    // Create a triangular rigid body
    void createTriangle(
        EntityManager* entityManager,
        PhysicsWorld* physicsWorld,
        const glm::vec2& position,
        float size,
        const glm::vec4& color = glm::vec4(0.7f, 0.7f, 0.7f, 1.0f)
    );
}