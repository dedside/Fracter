#include "TerrainRenderer.h"
#include "Renderer.h"
#include "Shader.h"
#include "TerrainManager.h"
#include <iostream>

TerrainRenderer::TerrainRenderer(TerrainManager* terrainManager, Renderer* renderer)
    : m_terrainManager(terrainManager)
    , m_renderer(renderer)
    , m_vao(0)
    , m_vbo(0)
{
    createShader();
    setupBuffers();

    std::cout << "TerrainRenderer initialized" << std::endl;
}

TerrainRenderer::~TerrainRenderer() {
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
}

void TerrainRenderer::createShader() {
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

void TerrainRenderer::setupBuffers() {
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

    // Allocate space for terrain vertices
    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 2 * 100, nullptr, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

    glBindVertexArray(0);
}

void TerrainRenderer::render() {
    const auto& pieces = m_terrainManager->getTerrainPieces();
    if (pieces.empty()) return;

    m_shader->bind();
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

    for (const auto& piece : pieces) {
        if (piece.vertices.size() < 3) continue;

        // Upload vertices
        std::vector<float> vertices;
        for (const auto& v : piece.vertices) {
            vertices.push_back(v.x);
            vertices.push_back(v.y);
        }

        glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(float), vertices.data());

        // Draw filled
        m_shader->setVec4("uColor", piece.color);
        glDrawArrays(GL_TRIANGLE_FAN, 0, piece.vertices.size());

        // Draw outline
        m_shader->setVec4("uColor", glm::vec4(0.0f, 0.0f, 0.0f, 1.0f));
        glLineWidth(2.0f);
        glDrawArrays(GL_LINE_LOOP, 0, piece.vertices.size());
        glLineWidth(1.0f);
    }

    glBindVertexArray(0);
    m_shader->unbind();
}