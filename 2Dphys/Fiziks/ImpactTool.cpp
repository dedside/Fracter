#include "ImpactTool.h"
#include "Renderer.h"
#include "Shader.h"
#include "Input.h"
#include "PhysicsWorld.h"
#include "RigidBody.h"
#include "FractureSystem.h"
#include "FractureVisualizer.h"
#include "GeometryUtils.h"
#include <GLFW/glfw3.h>
#include <iostream>

ImpactTool::ImpactTool(Renderer* renderer, PhysicsWorld* physicsWorld, FractureSystem* fractureSystem)
    : m_renderer(renderer)
    , m_physicsWorld(physicsWorld)
    , m_fractureSystem(fractureSystem)
    , m_vao(0)
    , m_vbo(0)
    , m_isDrawing(false)
    , m_drawStart(0.0f)
    , m_drawCurrent(0.0f)
    , m_mouseWorld(0.0f)
    , m_visualizeMode(false)
    , m_hasVisualization(false)
{
    createShader();
    setupBuffers();

    m_visualizer = std::make_unique<FractureVisualizer>(renderer, fractureSystem, physicsWorld);

    std::cout << "ImpactTool initialized (with caching)" << std::endl;
}

ImpactTool::~ImpactTool() {
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
}

void ImpactTool::createShader() {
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

void ImpactTool::setupBuffers() {
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 2 * 100, nullptr, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

    glBindVertexArray(0);
}

void ImpactTool::handleInput() {
    const glm::vec2* mouseWorld = Input::getMousePositionWorld();
    if (!mouseWorld) return;

    m_mouseWorld = *mouseWorld;

    // Start drawing
    if (Input::isMouseButtonPressed(GLFW_MOUSE_BUTTON_LEFT)) {
        m_isDrawing = true;
        m_drawStart = m_mouseWorld;
        m_drawCurrent = m_mouseWorld;

        if (m_visualizeMode) {
            m_hasVisualization = false;
            m_fractureSystem->clearFracture();
            m_visualizer->resetCache();  // Reset cache when starting new draw
        }
    }

    // Update while drawing
    if (m_isDrawing && Input::isMouseButtonDown(GLFW_MOUSE_BUTTON_LEFT)) {
        m_drawCurrent = m_mouseWorld;

        if (m_visualizeMode) {
            // Only recompute if mouse moved significantly
            if (m_visualizer->shouldRecompute(m_drawCurrent)) {
                computeFracturePreview();
                m_visualizer->updateLastComputePosition(m_drawCurrent);
            }
        }
    }

    // Apply on release
    if (m_isDrawing && Input::isMouseButtonReleased(GLFW_MOUSE_BUTTON_LEFT)) {
        m_isDrawing = false;

        glm::vec2 impactVector = m_drawCurrent - m_drawStart;
        float impactStrength = glm::length(impactVector);

        if (impactStrength > 0.05f) {
            if (m_visualizeMode) {
                // Visualization already computed, just apply it
                if (m_fractureSystem->hasFracture()) {
                    m_fractureSystem->applyFracture();
                    m_hasVisualization = false;
                    m_visualizer->resetCache();
                    std::cout << "Applied visualized fracture" << std::endl;

                    // Apply impulse to target entity
                    EntityID targetID = m_fractureSystem->getTargetEntity();
                    if (targetID != 0) {
                        glm::vec2 impulse = impactVector * 10.0f;
                        m_physicsWorld->applyImpulse(targetID, impulse, m_drawCurrent);
                    }
                }
            }
            else {
                // Compute and apply immediately
                m_fractureSystem->computeFracture(m_drawCurrent, impactVector);

                if (m_fractureSystem->hasFracture()) {
                    EntityID targetID = m_fractureSystem->getTargetEntity();

                    m_fractureSystem->applyFracture();

                    // Apply impulse
                    if (targetID != 0) {
                        glm::vec2 impulse = impactVector * 10.0f;
                        m_physicsWorld->applyImpulse(targetID, impulse, m_drawCurrent);
                    }

                    std::cout << "Applied immediate fracture" << std::endl;
                }
            }
        }
    }
}

void ImpactTool::computeFracturePreview() {
    glm::vec2 impactVector = m_drawCurrent - m_drawStart;
    float impactStrength = glm::length(impactVector);

    if (impactStrength < 0.05f) {
        return;
    }

    m_fractureSystem->computeFracture(m_drawCurrent, impactVector);
    m_hasVisualization = m_fractureSystem->hasFracture();
}

void ImpactTool::update() {
    // Nothing per-frame
}

void ImpactTool::render() {
    m_shader->bind();
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

    // Draw impact vector
    if (m_isDrawing) {
        float verts[] = {
            m_drawStart.x, m_drawStart.y,
            m_drawCurrent.x, m_drawCurrent.y
        };

        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);

        m_shader->setVec4("uColor", glm::vec4(1.0f, 0.0f, 0.0f, 1.0f));
        glLineWidth(3.0f);
        glDrawArrays(GL_LINES, 0, 2);
        glLineWidth(1.0f);

        // Circle at start
        const int segs = 16;
        float radius = 0.15f;
        std::vector<float> circle;

        for (int i = 0; i <= segs; i++) {
            float angle = (i / (float)segs) * 2.0f * 3.14159f;
            circle.push_back(m_drawStart.x + std::cos(angle) * radius);
            circle.push_back(m_drawStart.y + std::sin(angle) * radius);
        }

        glBufferData(GL_ARRAY_BUFFER, circle.size() * sizeof(float),
            circle.data(), GL_DYNAMIC_DRAW);

        m_shader->setVec4("uColor", glm::vec4(1.0f, 0.0f, 0.0f, 0.6f));
        glLineWidth(2.0f);
        glDrawArrays(GL_LINE_LOOP, 0, segs + 1);
        glLineWidth(1.0f);
    }

    glBindVertexArray(0);
    m_shader->unbind();

    // Render visualization
    if (m_visualizeMode && m_hasVisualization) {
        m_visualizer->render();
    }
}

void ImpactTool::applyVisualizedFracture() {
    if (m_hasVisualization) {
        m_fractureSystem->applyFracture();
        m_hasVisualization = false;
        m_visualizer->resetCache();
    }
}