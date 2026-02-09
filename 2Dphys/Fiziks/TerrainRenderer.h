#pragma once

#include <glm/glm.hpp>
#include <memory>
#include <GL/glew.h>

class Renderer;
class Shader;
class TerrainManager;

class TerrainRenderer {
public:
    TerrainRenderer(TerrainManager* terrainManager, Renderer* renderer);
    ~TerrainRenderer();

    void render();

private:
    void createShader();
    void setupBuffers();

    TerrainManager* m_terrainManager;
    Renderer* m_renderer;

    std::unique_ptr<Shader> m_shader;
    GLuint m_vao;
    GLuint m_vbo;
};