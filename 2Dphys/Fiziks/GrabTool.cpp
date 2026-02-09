#include "GrabTool.h"
#include "Renderer.h"
#include "Shader.h"
#include "Input.h"
#include "PhysicsWorld.h"
#include "RigidBody.h"
#include "GeometryUtils.h"
#include <GLFW/glfw3.h>
#include <iostream>

GrabTool::GrabTool(Renderer* renderer, PhysicsWorld* physicsWorld)
    : m_renderer(renderer)
    , m_physicsWorld(physicsWorld)
    , m_isGrabbing(false)
    , m_grabbedEntity(0)
    , m_grabOffset(0.0f)
    , m_mouseWorld(0.0f)
    , m_vao(0)
    , m_vbo(0)
{
    createShader();
    setupBuffers();

    std::cout << "GrabTool initialized" << std::endl;
}

GrabTool::~GrabTool() {
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
}

void GrabTool::createShader() {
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

void GrabTool::setupBuffers() {
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

    // Space for line (2 vertices)
    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 4, nullptr, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

    glBindVertexArray(0);
}

EntityID GrabTool::findNearestEntity(const glm::vec2& worldPoint, float maxDistance) {
    EntityID nearestEntity = 0;
    float nearestDist = maxDistance;

    const auto& bodies = m_physicsWorld->getRigidBodies();

    for (const auto& [entityID, body] : bodies) {
        if (body->isStatic) continue;  // Can't grab static objects
        if (body->perimeterVertices.size() < 3) continue;

        // Check if point is inside polygon or near edge
        std::vector<glm::vec2> worldVerts = body->getWorldPerimeterVertices();

        // First check if inside
        if (GeometryUtils::pointInPolygon(worldPoint, worldVerts)) {
            return entityID;  // Direct hit!
        }

        // Check distance to edges
        auto edgeResult = GeometryUtils::findClosestEdge(worldPoint, worldVerts);
        if (edgeResult.distance < nearestDist) {
            nearestDist = edgeResult.distance;
            nearestEntity = entityID;
        }
    }

    return nearestEntity;
}

void GrabTool::handleInput() {
    const glm::vec2* mouseWorld = Input::getMousePositionWorld();
    if (!mouseWorld) return;

    m_mouseWorld = *mouseWorld;

    // Start grabbing on left mouse button press
    if (Input::isMouseButtonPressed(GLFW_MOUSE_BUTTON_LEFT)) {
        EntityID entity = findNearestEntity(m_mouseWorld);

        if (entity != 0) {
            m_isGrabbing = true;
            m_grabbedEntity = entity;

            RigidBody* body = m_physicsWorld->getRigidBody(entity);
            if (body) {
                // Store offset from entity center to mouse position
                m_grabOffset = m_mouseWorld - body->position;

                // Stop the entity's motion when grabbed
                body->velocity = glm::vec2(0.0f);
                body->angularVelocity = 0.0f;

                std::cout << "Grabbed entity " << entity << std::endl;
            }
        }
    }

    // Release on mouse button release
    if (m_isGrabbing && Input::isMouseButtonReleased(GLFW_MOUSE_BUTTON_LEFT)) {
        std::cout << "Released entity " << m_grabbedEntity << std::endl;
        m_isGrabbing = false;
        m_grabbedEntity = 0;
    }
}

void GrabTool::update() {
    if (!m_isGrabbing || m_grabbedEntity == 0) return;

    RigidBody* body = m_physicsWorld->getRigidBody(m_grabbedEntity);
    if (!body) {
        // Entity was destroyed
        m_isGrabbing = false;
        m_grabbedEntity = 0;
        return;
    }

    // Move entity to follow mouse (with offset)
    glm::vec2 targetPos = m_mouseWorld - m_grabOffset;

    // Smooth spring-like movement
    float stiffness = 15.0f;
    glm::vec2 force = (targetPos - body->position) * stiffness;

    // Apply as velocity (direct control)
    body->velocity = force;

    // Dampen rotation
    body->angularVelocity *= 0.9f;
}

void GrabTool::render() {
    if (!m_isGrabbing || m_grabbedEntity == 0) return;

    RigidBody* body = m_physicsWorld->getRigidBody(m_grabbedEntity);
    if (!body) return;

    m_shader->bind();
    glBindVertexArray(m_vao);

    // Draw line from entity center to mouse cursor
    float vertices[] = {
        body->position.x, body->position.y,
        m_mouseWorld.x, m_mouseWorld.y
    };

    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);

    // Draw green line to indicate grabbing
    m_shader->setVec4("uColor", glm::vec4(0.0f, 1.0f, 0.0f, 1.0f));
    glLineWidth(3.0f);
    glDrawArrays(GL_LINES, 0, 2);
    glLineWidth(1.0f);

    // Draw circle at grab point
    const int segments = 16;
    float radius = 0.1f;
    std::vector<float> circleVerts;

    for (int i = 0; i <= segments; i++) {
        float angle = (i / (float)segments) * 2.0f * 3.14159f;
        circleVerts.push_back(m_mouseWorld.x + std::cos(angle) * radius);
        circleVerts.push_back(m_mouseWorld.y + std::sin(angle) * radius);
    }

    glBufferData(GL_ARRAY_BUFFER, circleVerts.size() * sizeof(float),
        circleVerts.data(), GL_DYNAMIC_DRAW);

    m_shader->setVec4("uColor", glm::vec4(0.0f, 1.0f, 0.0f, 0.8f));
    glLineWidth(2.0f);
    glDrawArrays(GL_LINE_LOOP, 0, segments + 1);
    glLineWidth(1.0f);

    glBindVertexArray(0);
    m_shader->unbind();
}