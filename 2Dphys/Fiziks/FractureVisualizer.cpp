#include "FractureVisualizer.h"
#include "Renderer.h"
#include "Shader.h"
#include "FractureSystem.h"
#include "PhysicsWorld.h"
#include "RigidBody.h"
#include "GeometryUtils.h"
#include <iostream>
#include <cmath>

FractureVisualizer::FractureVisualizer(Renderer* renderer, FractureSystem* fractureSystem, PhysicsWorld* physicsWorld)
    : m_renderer(renderer)
    , m_fractureSystem(fractureSystem)
    , m_physicsWorld(physicsWorld)
    , m_vao(0)
    , m_vbo(0)
    , m_lastComputedMousePos(0.0f, 0.0f)
    , m_hasLastCompute(false)
{
    createShader();
    setupBuffers();

    std::cout << "FractureVisualizer initialized" << std::endl;
}

FractureVisualizer::~FractureVisualizer() {
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
}

void FractureVisualizer::createShader() {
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

void FractureVisualizer::setupBuffers() {
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 2 * 1000, nullptr, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

    glBindVertexArray(0);
}

bool FractureVisualizer::shouldRecompute(const glm::vec2& currentMousePos) {
    if (!m_hasLastCompute) {
        return true;
    }

    // Check if mouse has moved significantly (threshold to avoid floating point jitter)
    float distMoved = glm::length(currentMousePos - m_lastComputedMousePos);
    return distMoved > 0.001f;
}

void FractureVisualizer::updateLastComputePosition(const glm::vec2& mousePos) {
    m_lastComputedMousePos = mousePos;
    m_hasLastCompute = true;
}

void FractureVisualizer::resetCache() {
    m_hasLastCompute = false;
}

void FractureVisualizer::render() {
    if (!m_fractureSystem->hasFracture()) {
        return;
    }

    EntityID targetID = m_fractureSystem->getTargetEntity();
    RigidBody* body = m_physicsWorld->getRigidBody(targetID);
    if (!body) {
        return;
    }

    m_shader->bind();
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // 1. Render impact radius (circle)
    const int circleSegments = 32;
    float impactRadius = m_fractureSystem->getImpactRadius();
    glm::vec2 impactPointLocal = m_fractureSystem->getImpactPoint();

    std::vector<glm::vec2> impactPointVec = { impactPointLocal };
    std::vector<glm::vec2> impactPointWorld = GeometryUtils::toWorldSpace(
        impactPointVec,
        body->position,
        body->rotation
    );
    glm::vec2 centerWorld = impactPointWorld[0];

    std::vector<float> circleVerts;
    for (int i = 0; i <= circleSegments; i++) {
        float angle = (i / (float)circleSegments) * 2.0f * M_PI;
        float x = centerWorld.x + std::cos(angle) * impactRadius;
        float y = centerWorld.y + std::sin(angle) * impactRadius;
        circleVerts.push_back(x);
        circleVerts.push_back(y);
    }

    glBufferSubData(GL_ARRAY_BUFFER, 0, circleVerts.size() * sizeof(float), circleVerts.data());

    m_shader->setVec4("uColor", glm::vec4(1.0f, 0.0f, 0.0f, 0.2f));
    glLineWidth(2.0f);
    glDrawArrays(GL_LINE_LOOP, 0, circleSegments + 1);

    // 2. Render chip polygon (if present)
    const ChipPolygon& chip = m_fractureSystem->getChipPolygon();
    if (chip.vertices.size() >= 3) {
        std::vector<glm::vec2> worldVerts = GeometryUtils::toWorldSpace(
            chip.vertices,
            body->position,
            body->rotation
        );

        std::vector<float> verts;
        for (const auto& v : worldVerts) {
            verts.push_back(v.x);
            verts.push_back(v.y);
        }

        glBufferSubData(GL_ARRAY_BUFFER, 0, verts.size() * sizeof(float), verts.data());

        m_shader->setVec4("uColor", glm::vec4(1.0f, 1.0f, 0.0f, 0.4f));
        glDrawArrays(GL_TRIANGLE_FAN, 0, worldVerts.size());

        m_shader->setVec4("uColor", glm::vec4(1.0f, 1.0f, 0.0f, 1.0f));
        glLineWidth(3.0f);
        glDrawArrays(GL_LINE_LOOP, 0, worldVerts.size());
    }

    // 3. Render crack segments
    const std::vector<CrackSegment>& cracks = m_fractureSystem->getCrackSegments();
    if (!cracks.empty()) {
        std::vector<float> crackVerts;

        for (const auto& crack : cracks) {
            std::vector<glm::vec2> localVerts = { crack.startPos, crack.endPos };
            std::vector<glm::vec2> worldVerts = GeometryUtils::toWorldSpace(
                localVerts,
                body->position,
                body->rotation
            );

            crackVerts.push_back(worldVerts[0].x);
            crackVerts.push_back(worldVerts[0].y);
            crackVerts.push_back(worldVerts[1].x);
            crackVerts.push_back(worldVerts[1].y);
        }

        if (!crackVerts.empty()) {
            glBufferSubData(GL_ARRAY_BUFFER, 0, crackVerts.size() * sizeof(float), crackVerts.data());

            m_shader->setVec4("uColor", glm::vec4(0.0f, 1.0f, 1.0f, 1.0f));
            glLineWidth(2.5f);
            glDrawArrays(GL_LINES, 0, crackVerts.size() / 2);
        }
    }

    glLineWidth(1.0f);
    glBindVertexArray(0);
    m_shader->unbind();
}