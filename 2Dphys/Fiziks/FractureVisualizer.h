#pragma once

#include <GL/glew.h>
#include <glm/glm.hpp>
#include <memory>

class Renderer;
class Shader;
class FractureSystem;
class PhysicsWorld;

class FractureVisualizer {
public:
    FractureVisualizer(Renderer* renderer, FractureSystem* fractureSystem, PhysicsWorld* physicsWorld);
    ~FractureVisualizer();

    void render();

    // Check if we need to recompute fracture (mouse moved)
    bool shouldRecompute(const glm::vec2& currentMousePos);
    void updateLastComputePosition(const glm::vec2& mousePos);
    void resetCache();

private:
    void createShader();
    void setupBuffers();

    Renderer* m_renderer;
    FractureSystem* m_fractureSystem;
    PhysicsWorld* m_physicsWorld;

    std::unique_ptr<Shader> m_shader;
    GLuint m_vao;
    GLuint m_vbo;

    // Caching to prevent recomputation
    glm::vec2 m_lastComputedMousePos;
    bool m_hasLastCompute;
};