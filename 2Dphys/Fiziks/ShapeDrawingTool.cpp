#include "ShapeDrawingTool.h"
#include "Renderer.h"
#include "Shader.h"
#include "Input.h"
#include "EntityManager.h"
#include "PhysicsWorld.h"
#include "RigidBody.h"
#include "GeometryUtils.h"
#include <GLFW/glfw3.h>
#include <iostream>

ShapeDrawingTool::ShapeDrawingTool(Renderer* renderer, EntityManager* entityManager, PhysicsWorld* physicsWorld)
    : m_renderer(renderer)
    , m_entityManager(entityManager)
    , m_physicsWorld(physicsWorld)
    , m_vao(0)
    , m_vbo(0)
    , m_mode(DrawingMode::None)
    , m_mouseWorld(0.0f)
    , m_isDrawingShape(false)
    , m_shapeStartWorld(0.0f)
    , m_shapeCurrentWorld(0.0f)
{
    createShader();
    setupBuffers();

    std::cout << "ShapeDrawingTool initialized" << std::endl;
}

ShapeDrawingTool::~ShapeDrawingTool() {
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
}

void ShapeDrawingTool::createShader() {
    std::string vertexShader = R"(
        #version 330 core
        layout(location = 0) in vec2 aPos;
        
        uniform CameraMatrices {
            mat4 projection;
            mat4 view;
        };
        
        void main() {
            gl_Position = projection * view * vec4(aPos, 0.0, 1.0);
        }
    )";

    std::string fragmentShader = R"(
        #version 330 core
        out vec4 FragColor;
        
        uniform vec4 uColor;
        
        void main() {
            FragColor = uColor;
        }
    )";

    m_shader = std::make_unique<Shader>(vertexShader, fragmentShader);
    m_renderer->bindShaderUBOs(m_shader.get());
}

void ShapeDrawingTool::setupBuffers() {
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 2 * 1000, nullptr, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

    glBindVertexArray(0);
}

void ShapeDrawingTool::setMode(DrawingMode mode) {
    // Cancel any in-progress drawing when switching modes
    if (m_mode == DrawingMode::Polygon) {
        m_polygonVertices.clear();
    }
    m_isDrawingShape = false;

    m_mode = mode;

    const char* modeName = "None";
    if (mode == DrawingMode::Polygon) modeName = "Polygon";
    else if (mode == DrawingMode::Rectangle) modeName = "Rectangle";
    else if (mode == DrawingMode::Triangle) modeName = "Triangle";

    std::cout << "Drawing mode: " << modeName << std::endl;
}

void ShapeDrawingTool::handleInput() {
    const glm::vec2* mouseWorld = Input::getMousePositionWorld();
    if (!mouseWorld) return;

    m_mouseWorld = *mouseWorld;

    switch (m_mode) {
    case DrawingMode::Polygon:
        handlePolygonInput();
        break;
    case DrawingMode::Rectangle:
        handleRectangleInput();
        break;
    case DrawingMode::Triangle:
        handleTriangleInput();
        break;
    default:
        break;
    }
}

void ShapeDrawingTool::handlePolygonInput() {
    // Left click: Add vertex
    if (Input::isMouseButtonPressed(GLFW_MOUSE_BUTTON_LEFT)) {
        m_polygonVertices.push_back(m_mouseWorld);
        std::cout << "Added vertex " << m_polygonVertices.size() << " at ("
            << m_mouseWorld.x << ", " << m_mouseWorld.y << ")" << std::endl;
    }

    // Right click: Finalize polygon (if at least 3 vertices)
    if (Input::isMouseButtonPressed(GLFW_MOUSE_BUTTON_RIGHT)) {
        if (m_polygonVertices.size() >= 3) {
            finalizePolygon();
        }
        else {
            std::cout << "Need at least 3 vertices to create polygon (have "
                << m_polygonVertices.size() << ")" << std::endl;
            cancelPolygon();
        }
    }

    // ESC: Cancel
    if (Input::isKeyPressed(GLFW_KEY_ESCAPE) && !m_polygonVertices.empty()) {
        cancelPolygon();
    }
}

void ShapeDrawingTool::finalizePolygon() {
    if (m_polygonVertices.size() < 3) return;

    std::cout << "Finalizing polygon with " << m_polygonVertices.size() << " vertices" << std::endl;

    // Calculate centroid
    glm::vec2 centroid(0.0f);
    for (const auto& v : m_polygonVertices) {
        centroid += v;
    }
    centroid /= static_cast<float>(m_polygonVertices.size());

    // Create entity
    Entity* entity = m_entityManager->createEntity("CustomPolygon");

    // Create rigid body
    RigidBody body;
    body.position = centroid;
    body.velocity = glm::vec2(0.0f);
    body.angularVelocity = 0.0f;
    body.rotation = 0.0f;
    body.restitution = 0.3f;
    body.friction = 0.5f;
    body.color = glm::vec4(0.4f, 0.7f, 0.5f, 1.0f);
    body.isStatic = false;
    body.affectedByGravity = true;

    // Convert to local space
    body.perimeterVertices.clear();
    for (uint32_t i = 0; i < m_polygonVertices.size(); i++) {
        glm::vec2 localVert = m_polygonVertices[i] - centroid;
        body.perimeterVertices.push_back(localVert);
    }

    // Ensure CCW order
    GeometryUtils::ensureCCW(body.perimeterVertices);

    // No cracks initially
    body.crackIndices.clear();

    // Calculate mass
    float area = body.calculateArea();
    body.mass = glm::max(area * 1.0f, 0.1f);
    body.momentOfInertia = body.calculateMomentOfInertia(&body);

    m_physicsWorld->addRigidBody(entity->getID(), body);

    std::cout << "Created polygon at (" << centroid.x << ", " << centroid.y << ")" << std::endl;

    // Clear vertices for next polygon
    m_polygonVertices.clear();
}

void ShapeDrawingTool::cancelPolygon() {
    std::cout << "Cancelled polygon drawing" << std::endl;
    m_polygonVertices.clear();
}

void ShapeDrawingTool::handleRectangleInput() {
    // Start drawing on press
    if (Input::isMouseButtonPressed(GLFW_MOUSE_BUTTON_LEFT)) {
        m_isDrawingShape = true;
        m_shapeStartWorld = m_mouseWorld;
        m_shapeCurrentWorld = m_mouseWorld;
    }

    // Update while holding
    if (m_isDrawingShape && Input::isMouseButtonDown(GLFW_MOUSE_BUTTON_LEFT)) {
        m_shapeCurrentWorld = m_mouseWorld;
    }

    // Finalize on release
    if (m_isDrawingShape && Input::isMouseButtonReleased(GLFW_MOUSE_BUTTON_LEFT)) {
        finalizeRectangle();
        m_isDrawingShape = false;
    }

    // Cancel
    if (Input::isKeyPressed(GLFW_KEY_ESCAPE) && m_isDrawingShape) {
        m_isDrawingShape = false;
        std::cout << "Cancelled rectangle drawing" << std::endl;
    }
}

void ShapeDrawingTool::finalizeRectangle() {
    glm::vec2 diff = m_shapeCurrentWorld - m_shapeStartWorld;
    float width = std::abs(diff.x);
    float height = std::abs(diff.y);

    // Minimum size check
    if (width < 0.2f || height < 0.2f) {
        std::cout << "Rectangle too small, cancelling" << std::endl;
        return;
    }

    glm::vec2 center = (m_shapeStartWorld + m_shapeCurrentWorld) * 0.5f;

    std::cout << "Creating rectangle at (" << center.x << ", " << center.y
        << ") size " << width << "x" << height << std::endl;

    // Create entity
    Entity* entity = m_entityManager->createEntity("Rectangle");

    // Create rigid body
    RigidBody body;
    body.position = center;
    body.velocity = glm::vec2(0.0f);
    body.angularVelocity = 0.0f;
    body.rotation = 0.0f;
    body.mass = width * height * 1.0f;
    body.restitution = 0.3f;
    body.friction = 0.5f;
    body.color = glm::vec4(0.7f, 0.5f, 0.3f, 1.0f);
    body.isStatic = false;
    body.affectedByGravity = true;

    // Create rectangle vertices (centered)
    float hw = width * 0.5f;
    float hh = height * 0.5f;
    body.perimeterVertices = {
        glm::vec2(-hw, -hh),
        glm::vec2(hw, -hh),
        glm::vec2(hw, hh),
        glm::vec2(-hw, hh)
    };

    body.crackIndices.clear();

    body.momentOfInertia = body.calculateMomentOfInertia(&body);

    m_physicsWorld->addRigidBody(entity->getID(), body);
}

void ShapeDrawingTool::handleTriangleInput() {
    // Start drawing on press
    if (Input::isMouseButtonPressed(GLFW_MOUSE_BUTTON_LEFT)) {
        m_isDrawingShape = true;
        m_shapeStartWorld = m_mouseWorld;
        m_shapeCurrentWorld = m_mouseWorld;
    }

    // Update while holding
    if (m_isDrawingShape && Input::isMouseButtonDown(GLFW_MOUSE_BUTTON_LEFT)) {
        m_shapeCurrentWorld = m_mouseWorld;
    }

    // Finalize on release
    if (m_isDrawingShape && Input::isMouseButtonReleased(GLFW_MOUSE_BUTTON_LEFT)) {
        finalizeTriangle();
        m_isDrawingShape = false;
    }

    // Cancel
    if (Input::isKeyPressed(GLFW_KEY_ESCAPE) && m_isDrawingShape) {
        m_isDrawingShape = false;
        std::cout << "Cancelled triangle drawing" << std::endl;
    }
}

void ShapeDrawingTool::finalizeTriangle() {
    glm::vec2 diff = m_shapeCurrentWorld - m_shapeStartWorld;
    float size = glm::length(diff);

    // Minimum size check
    if (size < 0.3f) {
        std::cout << "Triangle too small, cancelling" << std::endl;
        return;
    }

    glm::vec2 center = (m_shapeStartWorld + m_shapeCurrentWorld) * 0.5f;

    std::cout << "Creating triangle at (" << center.x << ", " << center.y
        << ") size " << size << std::endl;

    // Create entity
    Entity* entity = m_entityManager->createEntity("Triangle");

    // Create rigid body
    RigidBody body;
    body.position = center;
    body.velocity = glm::vec2(0.0f);
    body.angularVelocity = 0.0f;
    body.rotation = 0.0f;
    body.restitution = 0.3f;
    body.friction = 0.5f;
    body.color = glm::vec4(0.8f, 0.4f, 0.4f, 1.0f);
    body.isStatic = false;
    body.affectedByGravity = true;

    // Create equilateral triangle
    float h = size * 0.866f;
    body.perimeterVertices = {
        glm::vec2(0.0f, h * 0.666f),
        glm::vec2(-size * 0.5f, -h * 0.333f),
        glm::vec2(size * 0.5f, -h * 0.333f)
    };

    body.crackIndices.clear();

    float area = body.calculateArea();
    body.mass = glm::max(area * 1.0f, 0.1f);
    body.momentOfInertia = body.calculateMomentOfInertia(&body);

    m_physicsWorld->addRigidBody(entity->getID(), body);
}

void ShapeDrawingTool::update() {
    // Nothing per-frame
}

void ShapeDrawingTool::render() {
    if (m_mode == DrawingMode::None) return;

    m_shader->bind();
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Render polygon mode
    if (m_mode == DrawingMode::Polygon && !m_polygonVertices.empty()) {
        // Draw completed edges
        std::vector<float> vertices;
        for (size_t i = 0; i < m_polygonVertices.size(); i++) {
            const auto& v1 = m_polygonVertices[i];
            const auto& v2 = (i + 1 < m_polygonVertices.size())
                ? m_polygonVertices[i + 1]
                : m_mouseWorld;

            vertices.push_back(v1.x);
            vertices.push_back(v1.y);
            vertices.push_back(v2.x);
            vertices.push_back(v2.y);
        }

        glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(float), vertices.data());

        m_shader->setVec4("uColor", glm::vec4(0.0f, 1.0f, 1.0f, 0.8f));
        glLineWidth(2.0f);
        glDrawArrays(GL_LINES, 0, vertices.size() / 2);

        // Draw vertices as points
        vertices.clear();
        for (const auto& v : m_polygonVertices) {
            vertices.push_back(v.x);
            vertices.push_back(v.y);
        }
        glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(float), vertices.data());

        m_shader->setVec4("uColor", glm::vec4(1.0f, 1.0f, 0.0f, 1.0f));
        glPointSize(8.0f);
        glDrawArrays(GL_POINTS, 0, vertices.size() / 2);
        glPointSize(1.0f);

        // Draw preview line to mouse
        if (!m_polygonVertices.empty()) {
            float preview[] = {
                m_polygonVertices.back().x, m_polygonVertices.back().y,
                m_mouseWorld.x, m_mouseWorld.y
            };
            glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(preview), preview);

            m_shader->setVec4("uColor", glm::vec4(0.5f, 0.5f, 1.0f, 0.5f));
            glLineWidth(1.0f);
            glDrawArrays(GL_LINES, 0, 2);
        }

        glLineWidth(1.0f);
    }

    // Render rectangle/triangle preview
    if ((m_mode == DrawingMode::Rectangle || m_mode == DrawingMode::Triangle) && m_isDrawingShape) {
        std::vector<float> vertices;

        if (m_mode == DrawingMode::Rectangle) {
            // Draw rectangle preview
            glm::vec2 min(std::min(m_shapeStartWorld.x, m_shapeCurrentWorld.x),
                std::min(m_shapeStartWorld.y, m_shapeCurrentWorld.y));
            glm::vec2 max(std::max(m_shapeStartWorld.x, m_shapeCurrentWorld.x),
                std::max(m_shapeStartWorld.y, m_shapeCurrentWorld.y));

            vertices = {
                min.x, min.y,
                max.x, min.y,
                max.x, max.y,
                min.x, max.y
            };
        }
        else {
            // Draw triangle preview
            glm::vec2 center = (m_shapeStartWorld + m_shapeCurrentWorld) * 0.5f;
            glm::vec2 diff = m_shapeCurrentWorld - m_shapeStartWorld;
            float size = glm::length(diff);
            float h = size * 0.866f;

            glm::vec2 v1 = center + glm::vec2(0.0f, h * 0.666f);
            glm::vec2 v2 = center + glm::vec2(-size * 0.5f, -h * 0.333f);
            glm::vec2 v3 = center + glm::vec2(size * 0.5f, -h * 0.333f);

            vertices = {
                v1.x, v1.y,
                v2.x, v2.y,
                v3.x, v3.y
            };
        }

        glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(float), vertices.data());

        // Draw filled preview
        m_shader->setVec4("uColor", glm::vec4(1.0f, 1.0f, 0.0f, 0.2f));
        int drawMode = (m_mode == DrawingMode::Rectangle) ? GL_TRIANGLE_FAN : GL_TRIANGLES;
        glDrawArrays(drawMode, 0, vertices.size() / 2);

        // Draw outline
        m_shader->setVec4("uColor", glm::vec4(1.0f, 1.0f, 0.0f, 0.8f));
        glLineWidth(2.0f);
        glDrawArrays(GL_LINE_LOOP, 0, vertices.size() / 2);
        glLineWidth(1.0f);
    }

    glBindVertexArray(0);
    m_shader->unbind();
}