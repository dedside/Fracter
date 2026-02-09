#pragma once

#include <glm/glm.hpp>
#include <memory>
#include <functional>
#include <GL/glew.h>
#include "Entity.h"

class Renderer;
class Shader;
class PhysicsWorld;

class GrabTool {
public:
    GrabTool(Renderer* renderer, PhysicsWorld* physicsWorld);
    ~GrabTool();

    void handleInput();
    void update();
    void render();

    // Set callback for entity selection (called when right-clicking)
    void setOnEntitySelectedCallback(std::function<void(EntityID)> callback) {
        m_onEntitySelected = callback;
    }

private:
    void createShader();
    void setupBuffers();

    EntityID findNearestEntity(const glm::vec2& worldPoint, float maxDistance = 2.0f);

    Renderer* m_renderer;
    PhysicsWorld* m_physicsWorld;

    // Grab state
    bool m_isGrabbing;
    EntityID m_grabbedEntity;
    glm::vec2 m_grabOffset;  // Offset from entity center to grab point
    glm::vec2 m_mouseWorld;

    // Entity selection callback
    std::function<void(EntityID)> m_onEntitySelected;

    // Rendering
    std::unique_ptr<Shader> m_shader;
    GLuint m_vao;
    GLuint m_vbo;
};