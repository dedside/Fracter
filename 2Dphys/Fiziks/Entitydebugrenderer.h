#pragma once

#include <GL/glew.h>
#include <glm/glm.hpp>
#include <memory>
#include <vector>
#include "Entity.h"

class Renderer;
class Shader;
class PhysicsWorld;
class TextRenderer;
class TextBox;
struct TextGroup;

class EntityDebugRenderer {
public:
    EntityDebugRenderer(Renderer* renderer, PhysicsWorld* physicsWorld, TextRenderer* textRenderer);
    ~EntityDebugRenderer();

    void render();

    void setEnabled(bool enabled) { m_enabled = enabled; }
    bool isEnabled() const { return m_enabled; }

    void setSelectedEntity(EntityID entityID);
    EntityID getSelectedEntity() const { return m_selectedEntity; }

private:
    void createShader();
    void setupBuffers();
    void createTextBoxesForEntity();  // Create all text boxes when entity is selected
    void updateTextValues();          // Update text values every frame
    void renderVertexIndices();

    // Track vertex label info
    struct VertexLabelInfo {
        TextBox* textBox;        // Pointer to the text box showing vertex index
        size_t vertexIndex;      // Which vertex this label corresponds to
        std::vector<float> lineVertices;  // 4 floats: x1, y1, x2, y2
    };

    Renderer* m_renderer;
    PhysicsWorld* m_physicsWorld;
    TextRenderer* m_textRenderer;
    TextGroup* m_textGroup;  // Direct pointer to EntityDebug group

    std::unique_ptr<Shader> m_shader;
    GLuint m_vao;
    GLuint m_vbo;

    bool m_enabled;
    EntityID m_selectedEntity;

    // Info panel text boxes
    TextBox* m_entityIdText;
    TextBox* m_positionText;
    TextBox* m_rotationText;
    TextBox* m_velocityText;
    TextBox* m_angularVelText;
    TextBox* m_massText;
    TextBox* m_momentText;
    TextBox* m_vertexCountText;
    std::vector<TextBox*> m_vertexListTexts;

    // Vertex index labels (in world space)
    std::vector<VertexLabelInfo> m_vertexLabels;
};