#pragma once

#include <GL/glew.h>
#include <glm/glm.hpp>
#include <memory>
#include "Entity.h"

class Renderer;
class Shader;
class PhysicsWorld;
class FractureSystem;
class FractureVisualizer;

class ImpactTool {
public:
    ImpactTool(Renderer* renderer, PhysicsWorld* physicsWorld, FractureSystem* fractureSystem);
    ~ImpactTool();

    void handleInput();
    void update();
    void render();

    void setVisualizeMode(bool enabled) { m_visualizeMode = enabled; }
    bool getVisualizeMode() const { return m_visualizeMode; }
    bool hasVisualization() const { return m_hasVisualization; }

    void applyVisualizedFracture();

private:
    void createShader();
    void setupBuffers();

    EntityID findEntityAtPoint(const glm::vec2& worldPoint);
    void computeFracturePreview();

    Renderer* m_renderer;
    PhysicsWorld* m_physicsWorld;
    FractureSystem* m_fractureSystem;
    std::unique_ptr<FractureVisualizer> m_visualizer;

    std::unique_ptr<Shader> m_shader;
    GLuint m_vao;
    GLuint m_vbo;

    // Drawing state
    bool m_isDrawing;
    glm::vec2 m_drawStart;
    glm::vec2 m_drawCurrent;
    glm::vec2 m_mouseWorld;

    // Visualization state
    bool m_visualizeMode;
    bool m_hasVisualization;
};