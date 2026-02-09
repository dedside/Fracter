#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>

class Renderer;
class Shader;

// Glyph data stored in UBO (std140 layout)
struct GlyphData {
    glm::vec2 uvOffset;
    glm::vec2 uvSize;
    glm::vec2 size;
    glm::vec2 bearing;
    glm::vec3 padding;  // std140 alignment
    float advance;
};

// Per-glyph instance data
struct GlyphInstance {
    glm::vec2 offset;   // Offset from text box origin
    uint32_t glyphID;   // Index into glyph UBO
    uint32_t padding;   // Align to 16 bytes
};

// Text box definition
struct TextBox {
    std::string text;
    glm::vec2 position;
    float scale;
    uint32_t colorID;
    bool worldSpace;
    bool visible;
    bool dirty;  // Need to rebuild instances

    std::vector<GlyphInstance> instances;

    TextBox() : position(0.0f), scale(1.0f), colorID(0),
        worldSpace(false), visible(true), dirty(true) {}
};

// Text group for organization
struct TextGroup {
    std::string name;
    std::vector<TextBox*> textBoxes;
    bool visible;

    TextGroup(const std::string& n) : name(n), visible(true) {}
    ~TextGroup() {
        for (auto* box : textBoxes) delete box;
    }
};

class TextRenderer {
public:
    TextRenderer(Renderer* renderer, int fontSize = 48);
    ~TextRenderer();

    void render();

    // Text group management
    TextGroup* createGroup(const std::string& name);
    TextGroup* getGroup(const std::string& name);
    void deleteGroup(const std::string& name);

    // Text box management
    TextBox* addText(const std::string& groupName, const std::string& text,
        const glm::vec2& position, float scale = 1.0f,
        uint32_t colorID = 0, bool worldSpace = false);

    void updateText(TextBox* box, const std::string& text);
    void setTextPosition(TextBox* box, const glm::vec2& position);
    void setTextScale(TextBox* box, float scale);
    void setTextColor(TextBox* box, uint32_t colorID);
    void setTextVisible(TextBox* box, bool visible);

    // Group visibility
    void setGroupVisible(const std::string& name, bool visible);

    // Color palette (8 colors)
    void setColor(uint32_t index, const glm::vec4& color);
    glm::vec4 getColor(uint32_t index) const;

    // Helper to get line height for positioning
    float getLineHeight() const { return m_lineHeight; }

private:
    void initFreeType(int fontSize);
    void createAtlas();
    void setupBuffers();
    void createShader();
    void rebuildInstances(TextBox* box);

    Renderer* m_renderer;
    std::unique_ptr<Shader> m_shader;

    // FreeType
    FT_Library m_ft;
    FT_Face m_face;

    // Font atlas
    GLuint m_atlasTexture;
    int m_atlasWidth;
    int m_atlasHeight;

    // Glyph data (ASCII 32-126, 95 glyphs)
    static constexpr int GLYPH_COUNT = 95;
    static constexpr int FIRST_CHAR = 32;
    GlyphData m_glyphData[GLYPH_COUNT];
    float m_lineHeight;

    // UBOs
    GLuint m_glyphUBO;
    GLuint m_colorUBO;

    // Color palette
    static constexpr int COLOR_COUNT = 8;
    glm::vec4 m_colors[COLOR_COUNT];

    // Rendering
    GLuint m_quadVAO, m_quadVBO;
    GLuint m_instanceVBO;

    // Text groups
    std::unordered_map<std::string, std::unique_ptr<TextGroup>> m_groups;

    std::string m_fontPath = "Fiziks/Fonts/cour.ttf";
};