#pragma once

#include <glm/glm.hpp>
#include <vector>
#include <memory>
#include <GL/glew.h>

class Renderer;
class Shader;
class EntityManager;
class PhysicsWorld;

enum class DrawingMode {
    None,
    Polygon,
    Rectangle,
    Triangle
};

class ShapeDrawingTool {
public:
    ShapeDrawingTool(Renderer* renderer, EntityManager* entityManager, PhysicsWorld* physicsWorld);
    ~ShapeDrawingTool();

    void handleInput();
    void update();
    void render();

    void setMode(DrawingMode mode);
    DrawingMode getMode() const { return m_mode; }

private:
    void createShader();
    void setupBuffers();

    // Polygon mode
    void handlePolygonInput();
    void finalizePolygon();
    void cancelPolygon();

    // Rectangle mode
    void handleRectangleInput();
    void finalizeRectangle();

    // Triangle mode
    void handleTriangleInput();
    void finalizeTriangle();

    Renderer* m_renderer;
    EntityManager* m_entityManager;
    PhysicsWorld* m_physicsWorld;

    std::unique_ptr<Shader> m_shader;
    GLuint m_vao;
    GLuint m_vbo;

    DrawingMode m_mode;

    // Polygon drawing state
    std::vector<glm::vec2> m_polygonVertices;  // In world space
    glm::vec2 m_mouseWorld;

    // Rectangle/Triangle drawing state
    bool m_isDrawingShape;
    glm::vec2 m_shapeStartWorld;
    glm::vec2 m_shapeCurrentWorld;
};