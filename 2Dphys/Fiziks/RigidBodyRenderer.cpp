#include "RigidBodyRenderer.h"
#include "Renderer.h"
#include "Shader.h"
#include "PhysicsWorld.h"
#include "RigidBody.h"
#include "GeometryUtils.h"
#include <iostream>

RigidBodyRenderer::RigidBodyRenderer(Renderer* renderer, PhysicsWorld* physicsWorld)
    : m_renderer(renderer)
    , m_physicsWorld(physicsWorld)
    , m_vao(0)
    , m_vbo(0)
    , m_ebo(0)
{
    createShader();
    setupBuffers();

    std::cout << "RigidBodyRenderer initialized (indexed crack rendering)" << std::endl;
}

RigidBodyRenderer::~RigidBodyRenderer() {
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
    if (m_ebo) glDeleteBuffers(1, &m_ebo);
}

void RigidBodyRenderer::createShader() {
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

void RigidBodyRenderer::setupBuffers() {
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glGenBuffers(1, &m_ebo);

    glBindVertexArray(m_vao);

    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 2 * 200, nullptr, GL_DYNAMIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(uint32_t) * 200, nullptr, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

    glBindVertexArray(0);
}

bool RigidBodyRenderer::isConvex(const std::vector<glm::vec2>& vertices) {
    if (vertices.size() < 3) return true;

    bool gotNegative = false;
    bool gotPositive = false;

    size_t n = vertices.size();
    for (size_t i = 0; i < n; i++) {
        size_t i1 = i;
        size_t i2 = (i + 1) % n;
        size_t i3 = (i + 2) % n;

        glm::vec2 v1 = vertices[i2] - vertices[i1];
        glm::vec2 v2 = vertices[i3] - vertices[i2];

        float cross = v1.x * v2.y - v1.y * v2.x;

        if (cross < 0) gotNegative = true;
        if (cross > 0) gotPositive = true;

        if (gotNegative && gotPositive) return false;
    }

    return true;
}

void RigidBodyRenderer::render() {
    const auto& bodies = m_physicsWorld->getRigidBodies();
    if (bodies.empty()) return;

    m_shader->bind();
    glBindVertexArray(m_vao);

    for (const auto& [entityID, body] : bodies) {
        if (body->perimeterVertices.size() < 3) continue;

        // ========================================
        // PART 1: Render perimeter (shape)
        // ========================================

        std::vector<glm::vec2> worldVertices = body->getWorldPerimeterVertices();

        // Upload perimeter vertices
        std::vector<float> vertices;
        for (const auto& v : worldVertices) {
            vertices.push_back(v.x);
            vertices.push_back(v.y);
        }

        glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(float), vertices.data());

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        // Check if polygon is convex
        bool convex = isConvex(worldVertices);

        if (convex) {
            // For convex polygons, use TRIANGLE_FAN (fast)
            m_shader->setVec4("uColor", body->color);
            glDrawArrays(GL_TRIANGLE_FAN, 0, worldVertices.size());
        }
        else {
            // For concave polygons, use fan from centroid
            glm::vec2 centroid(0.0f);
            for (const auto& v : worldVertices) {
                centroid += v;
            }
            centroid /= (float)worldVertices.size();

            for (size_t i = 0; i < worldVertices.size(); i++) {
                size_t j = (i + 1) % worldVertices.size();

                float triVerts[] = {
                    centroid.x, centroid.y,
                    worldVertices[i].x, worldVertices[i].y,
                    worldVertices[j].x, worldVertices[j].y
                };

                glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(triVerts), triVerts);

                glm::vec4 color = body->color * 0.9f;
                color.a = body->color.a;
                m_shader->setVec4("uColor", color);
                glDrawArrays(GL_TRIANGLES, 0, 3);
            }

            // Re-upload all vertices for outline
            glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(float), vertices.data());
        }

        // Draw outline
        m_shader->setVec4("uColor", glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
        glLineWidth(2.0f);
        glDrawArrays(GL_LINE_LOOP, 0, worldVertices.size());
        glLineWidth(1.0f);

        // ========================================
        // PART 2: Render cracks using glDrawElements
        // ========================================

        if (!body->crackVertices.empty() && !body->crackIndices.empty()) {
            std::vector<glm::vec2> worldCracks = body->getWorldCrackVertices();

            // Upload crack vertices
            std::vector<float> crackVerts;
            for (const auto& v : worldCracks) {
                crackVerts.push_back(v.x);
                crackVerts.push_back(v.y);
            }

            glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
            glBufferSubData(GL_ARRAY_BUFFER, 0, crackVerts.size() * sizeof(float), crackVerts.data());

            // Upload crack indices
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ebo);
            glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0,
                body->crackIndices.size() * sizeof(uint32_t),
                body->crackIndices.data());

            // Draw cracks using indexed rendering
            m_shader->setVec4("uColor", glm::vec4(0.2f, 0.2f, 0.2f, 0.8f));
            glLineWidth(1.5f);
            glDrawElements(GL_LINES, body->crackIndices.size(), GL_UNSIGNED_INT, 0);
            glLineWidth(1.0f);
        }
    }

    glBindVertexArray(0);
    m_shader->unbind();
}