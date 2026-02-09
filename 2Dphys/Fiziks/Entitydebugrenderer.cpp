#include "EntityDebugRenderer.h"
#include "Renderer.h"
#include "Shader.h"
#include "PhysicsWorld.h"
#include "RigidBody.h"
#include "TextRenderer.h"
#include "GeometryUtils.h"
#include <iostream>
#include <sstream>
#include <iomanip>

EntityDebugRenderer::EntityDebugRenderer(Renderer* renderer, PhysicsWorld* physicsWorld, TextRenderer* textRenderer)
    : m_renderer(renderer)
    , m_physicsWorld(physicsWorld)
    , m_textRenderer(textRenderer)
    , m_textGroup(nullptr)
    , m_vao(0)
    , m_vbo(0)
    , m_enabled(false)
    , m_selectedEntity(0)
    , m_entityIdText(nullptr)
    , m_positionText(nullptr)
    , m_rotationText(nullptr)
    , m_velocityText(nullptr)
    , m_angularVelText(nullptr)
    , m_massText(nullptr)
    , m_momentText(nullptr)
    , m_vertexCountText(nullptr)
{
    createShader();
    setupBuffers();

    // Create the text group and keep a pointer to it
    m_textGroup = m_textRenderer->createGroup("EntityDebug");
    m_textGroup->visible = false;  // Hidden by default

    std::cout << "EntityDebugRenderer initialized" << std::endl;
}

EntityDebugRenderer::~EntityDebugRenderer() {
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
}

void EntityDebugRenderer::createShader() {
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

void EntityDebugRenderer::setupBuffers() {
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 2 * 100, nullptr, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

    glBindVertexArray(0);
}

void EntityDebugRenderer::setSelectedEntity(EntityID entityID) {
    if (m_selectedEntity == entityID) {
        return; // Same entity, no need to rebuild
    }

    m_selectedEntity = entityID;

    // Clear all existing text boxes
    m_textGroup->textBoxes.clear();

    // Clear our pointers
    m_entityIdText = nullptr;
    m_positionText = nullptr;
    m_rotationText = nullptr;
    m_velocityText = nullptr;
    m_angularVelText = nullptr;
    m_massText = nullptr;
    m_momentText = nullptr;
    m_vertexCountText = nullptr;
    m_vertexListTexts.clear();
    m_vertexLabels.clear();

    if (entityID == 0 || !m_enabled) {
        m_textGroup->visible = false;
        return;
    }

    // Create all text boxes for this entity
    createTextBoxesForEntity();
    m_textGroup->visible = true;
}

void EntityDebugRenderer::createTextBoxesForEntity() {
    RigidBody* body = m_physicsWorld->getRigidBody(m_selectedEntity);
    if (!body || body->perimeterVertices.size() < 3) return;

    std::vector<glm::vec2> worldVerts = body->getWorldPerimeterVertices();

    // Get screen dimensions for positioning
    glm::vec2 screenSize = m_renderer->getScreenDimensions();
    float rightEdge = screenSize.x - 10.0f;
    float bottomEdge = screenSize.y - 10.0f;
    float lineHeight = m_textRenderer->getLineHeight() * 0.4f;

    // Start from bottom right, going up
    float yPos = bottomEdge;

    // Create info panel text boxes (values will be set in updateTextValues)
    m_entityIdText = m_textRenderer->addText("EntityDebug", "", glm::vec2(rightEdge - 200.0f, yPos), 0.4f, 7, false);
    yPos -= lineHeight;

    m_positionText = m_textRenderer->addText("EntityDebug", "", glm::vec2(rightEdge - 300.0f, yPos), 0.4f, 7, false);
    yPos -= lineHeight;

    m_rotationText = m_textRenderer->addText("EntityDebug", "", glm::vec2(rightEdge - 200.0f, yPos), 0.4f, 7, false);
    yPos -= lineHeight;

    m_velocityText = m_textRenderer->addText("EntityDebug", "", glm::vec2(rightEdge - 300.0f, yPos), 0.4f, 7, false);
    yPos -= lineHeight;

    m_angularVelText = m_textRenderer->addText("EntityDebug", "", glm::vec2(rightEdge - 200.0f, yPos), 0.4f, 7, false);
    yPos -= lineHeight;

    m_massText = m_textRenderer->addText("EntityDebug", "", glm::vec2(rightEdge - 150.0f, yPos), 0.4f, 7, false);
    yPos -= lineHeight;

    m_momentText = m_textRenderer->addText("EntityDebug", "", glm::vec2(rightEdge - 250.0f, yPos), 0.4f, 7, false);
    yPos -= lineHeight;

    m_vertexCountText = m_textRenderer->addText("EntityDebug", "", glm::vec2(rightEdge - 150.0f, yPos), 0.4f, 7, false);
    yPos -= lineHeight;

    // Separator
    m_textRenderer->addText("EntityDebug", "--- Vertices (Local) ---", glm::vec2(rightEdge - 200.0f, yPos), 0.4f, 7, false);
    yPos -= lineHeight;

    // Create text boxes for each vertex in local coordinates
    for (size_t i = 0; i < body->perimeterVertices.size(); i++) {
        TextBox* box = m_textRenderer->addText("EntityDebug", "", glm::vec2(rightEdge - 300.0f, yPos), 0.4f, 6, false);
        m_vertexListTexts.push_back(box);
        yPos -= lineHeight;
    }

    // Create vertex index labels in world space
    for (size_t i = 0; i < worldVerts.size(); i++) {
        glm::vec2 vertPos = worldVerts[i];
        glm::vec2 center = body->position;
        glm::vec2 toVertex = glm::normalize(vertPos - center);
        glm::vec2 textPos = vertPos + toVertex * 0.3f;

        VertexLabelInfo info;
        info.vertexIndex = i;

        std::stringstream ss;
        ss << i;
        info.textBox = m_textRenderer->addText("EntityDebug", ss.str(), textPos, 0.4f, 6, true); // worldSpace = true

        // Pre-allocate line vertices (will be set in updateTextValues)
        info.lineVertices.resize(4);
        info.lineVertices[0] = vertPos.x;
        info.lineVertices[1] = vertPos.y;
        info.lineVertices[2] = textPos.x;
        info.lineVertices[3] = textPos.y;

        m_vertexLabels.push_back(info);
    }

    // Initial value update
    updateTextValues();
}

void EntityDebugRenderer::updateTextValues() {
    if (m_selectedEntity == 0 || !m_enabled) return;

    RigidBody* body = m_physicsWorld->getRigidBody(m_selectedEntity);
    if (!body || body->perimeterVertices.size() < 3) return;

    std::vector<glm::vec2> worldVerts = body->getWorldPerimeterVertices();

    std::stringstream ss;
    ss << std::fixed << std::setprecision(2);

    // Update info panel values
    if (m_entityIdText) {
        ss << "Entity ID: " << m_selectedEntity;
        m_textRenderer->updateText(m_entityIdText, ss.str());
        ss.str("");
    }

    if (m_positionText) {
        ss << "Position: (" << body->position.x << ", " << body->position.y << ")";
        m_textRenderer->updateText(m_positionText, ss.str());
        ss.str("");
    }

    if (m_rotationText) {
        ss << "Rotation: " << body->rotation << " rad";
        m_textRenderer->updateText(m_rotationText, ss.str());
        ss.str("");
    }

    if (m_velocityText) {
        ss << "Velocity: (" << body->velocity.x << ", " << body->velocity.y << ")";
        m_textRenderer->updateText(m_velocityText, ss.str());
        ss.str("");
    }

    if (m_angularVelText) {
        ss << "Angular Vel: " << body->angularVelocity;
        m_textRenderer->updateText(m_angularVelText, ss.str());
        ss.str("");
    }

    if (m_massText) {
        ss << "Mass: " << body->mass;
        m_textRenderer->updateText(m_massText, ss.str());
        ss.str("");
    }

    if (m_momentText) {
        ss << "Moment of Inertia: " << body->momentOfInertia;
        m_textRenderer->updateText(m_momentText, ss.str());
        ss.str("");
    }

    if (m_vertexCountText) {
        ss << "Vertices: " << body->perimeterVertices.size();
        m_textRenderer->updateText(m_vertexCountText, ss.str());
        ss.str("");
    }

    // Update vertex list (local coordinates)
    for (size_t i = 0; i < m_vertexListTexts.size() && i < body->perimeterVertices.size(); i++) {
        ss << "[" << i << "] (" << body->perimeterVertices[i].x << ", " << body->perimeterVertices[i].y << ")";
        m_textRenderer->updateText(m_vertexListTexts[i], ss.str());
        ss.str("");
    }

    // Update vertex label positions and line vertices
    for (size_t i = 0; i < m_vertexLabels.size() && i < worldVerts.size(); i++) {
        glm::vec2 vertPos = worldVerts[i];
        glm::vec2 center = body->position;
        glm::vec2 toVertex = glm::normalize(vertPos - center);
        glm::vec2 textPos = vertPos + toVertex * 0.3f;

        // Update text position
        m_textRenderer->setTextPosition(m_vertexLabels[i].textBox, textPos);
		glm::vec2 textScreenPos = GeometryUtils::ScreenToWorld(m_vertexListTexts[i]->position);
        // Update line vertices
        m_vertexLabels[i].lineVertices[0] = vertPos.x;
        m_vertexLabels[i].lineVertices[1] = vertPos.y;
		m_vertexLabels[i].lineVertices[2] = textScreenPos.x;
        m_vertexLabels[i].lineVertices[3] = textScreenPos.y;
    }
}

void EntityDebugRenderer::render() {
    if (!m_enabled || m_selectedEntity == 0) return;

    RigidBody* body = m_physicsWorld->getRigidBody(m_selectedEntity);
    if (!body || body->perimeterVertices.size() < 3) return;

    // Update values every frame
    updateTextValues();

    // Render visual elements (lines and vertex points)
    renderVertexIndices();
}

void EntityDebugRenderer::renderVertexIndices() {
    RigidBody* body = m_physicsWorld->getRigidBody(m_selectedEntity);
    if (!body) return;

    std::vector<glm::vec2> worldVerts = body->getWorldPerimeterVertices();

    m_shader->bind();
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

    // Draw lines and points for each vertex
    for (size_t i = 0; i < m_vertexLabels.size() && i < worldVerts.size(); i++) {
        const auto& label = m_vertexLabels[i];
        glm::vec2 vertPos = worldVerts[i];

        // Draw line from vertex to text position
        glBufferSubData(GL_ARRAY_BUFFER, 0, label.lineVertices.size() * sizeof(float), label.lineVertices.data());

        m_shader->setVec4("uColor", glm::vec4(0.0f, 1.0f, 1.0f, 0.8f));
        glLineWidth(1.5f);
        glDrawArrays(GL_LINES, 0, 2);

        // Draw vertex point
        float pointSize = 0.08f;
        float squareVerts[] = {
            vertPos.x - pointSize, vertPos.y - pointSize,
            vertPos.x + pointSize, vertPos.y - pointSize,
            vertPos.x + pointSize, vertPos.y + pointSize,
            vertPos.x - pointSize, vertPos.y - pointSize,
            vertPos.x + pointSize, vertPos.y + pointSize,
            vertPos.x - pointSize, vertPos.y + pointSize
        };

        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(squareVerts), squareVerts);
        m_shader->setVec4("uColor", glm::vec4(1.0f, 0.0f, 1.0f, 1.0f));
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }

    glLineWidth(1.0f);
    glBindVertexArray(0);
    m_shader->unbind();
}