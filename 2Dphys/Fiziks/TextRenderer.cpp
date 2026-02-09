#include "TextRenderer.h"
#include "Renderer.h"
#include "Shader.h"
#include <iostream>
#include <algorithm>

TextRenderer::TextRenderer(Renderer* renderer, int fontSize)
    : m_renderer(renderer)
    , m_ft(nullptr)
    , m_face(nullptr)
    , m_atlasTexture(0)
    , m_atlasWidth(0)
    , m_atlasHeight(0)
    , m_lineHeight(0.0f)
    , m_glyphUBO(0)
    , m_colorUBO(0)
    , m_quadVAO(0), m_quadVBO(0)
    , m_instanceVBO(0) {

    // Initialize color palette
    m_colors[0] = glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);  // White
    m_colors[1] = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);  // Black
    m_colors[2] = glm::vec4(1.0f, 0.0f, 0.0f, 1.0f);  // Red
    m_colors[3] = glm::vec4(0.0f, 1.0f, 0.0f, 1.0f);  // Green
    m_colors[4] = glm::vec4(0.0f, 0.0f, 1.0f, 1.0f);  // Blue
    m_colors[5] = glm::vec4(1.0f, 1.0f, 0.0f, 1.0f);  // Yellow
    m_colors[6] = glm::vec4(1.0f, 0.0f, 1.0f, 1.0f);  // Magenta
    m_colors[7] = glm::vec4(0.0f, 1.0f, 1.0f, 1.0f);  // Cyan

    initFreeType(fontSize);
    createAtlas();
    setupBuffers();
    createShader();
}

TextRenderer::~TextRenderer() {
    if (m_atlasTexture) glDeleteTextures(1, &m_atlasTexture);
    if (m_glyphUBO) glDeleteBuffers(1, &m_glyphUBO);
    if (m_colorUBO) glDeleteBuffers(1, &m_colorUBO);
    if (m_quadVAO) glDeleteVertexArrays(1, &m_quadVAO);
    if (m_quadVBO) glDeleteBuffers(1, &m_quadVBO);
    if (m_instanceVBO) glDeleteBuffers(1, &m_instanceVBO);

    if (m_face) FT_Done_Face(m_face);
    if (m_ft) FT_Done_FreeType(m_ft);
}

void TextRenderer::initFreeType(int fontSize) {
    if (FT_Init_FreeType(&m_ft)) {
        std::cerr << "Failed to init FreeType" << std::endl;
        return;
    }

    if (FT_New_Face(m_ft, m_fontPath.c_str(), 0, &m_face)) {
        std::cerr << "Failed to load font: " << m_fontPath << std::endl;
        return;
    }

    FT_Set_Pixel_Sizes(m_face, 0, fontSize);
    m_lineHeight = (m_face->size->metrics.height >> 6);
}

void TextRenderer::createAtlas() {
    // Calculate atlas dimensions
    int maxDim = (1 + m_lineHeight) * std::ceil(std::sqrt(GLYPH_COUNT));
    m_atlasWidth = 1;
    while (m_atlasWidth < maxDim) m_atlasWidth <<= 1;
    m_atlasHeight = m_atlasWidth;

    // Create texture
    glGenTextures(1, &m_atlasTexture);
    glBindTexture(GL_TEXTURE_2D, m_atlasTexture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, m_atlasWidth, m_atlasHeight,
        0, GL_RED, GL_UNSIGNED_BYTE, nullptr);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // Pack glyphs
    int x = 0, y = 0, rowH = 0;

    for (int i = 0; i < GLYPH_COUNT; i++) {
        if (FT_Load_Char(m_face, FIRST_CHAR + i, FT_LOAD_RENDER)) {
            std::cerr << "Failed to load glyph " << (FIRST_CHAR + i) << std::endl;
            continue;
        }

        FT_GlyphSlot g = m_face->glyph;

        if (x + g->bitmap.width >= m_atlasWidth) {
            x = 0;
            y += rowH;
            rowH = 0;
        }

        glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, g->bitmap.width, g->bitmap.rows,
            GL_RED, GL_UNSIGNED_BYTE, g->bitmap.buffer);

        m_glyphData[i].uvOffset = glm::vec2((float)x / m_atlasWidth, (float)y / m_atlasHeight);
        m_glyphData[i].uvSize = glm::vec2((float)g->bitmap.width / m_atlasWidth,
            (float)g->bitmap.rows / m_atlasHeight);
        m_glyphData[i].size = glm::vec2(g->bitmap.width, g->bitmap.rows);
        m_glyphData[i].bearing = glm::vec2(g->bitmap_left, g->bitmap_top);
        m_glyphData[i].advance = g->advance.x / 64.0f;

        x += g->bitmap.width + 1;
        rowH = std::max(rowH, (int)g->bitmap.rows);
    }

    glBindTexture(GL_TEXTURE_2D, 0);
    std::cout << "Atlas created: " << m_atlasWidth << "x" << m_atlasHeight << std::endl;
}

void TextRenderer::setupBuffers() {
    // Quad vertices (unit square) - matching UI: top-left origin
    float quad[] = {
        0.0f, 1.0f,  0.0f, 1.0f,  // top-left
        0.0f, 0.0f,  0.0f, 0.0f,  // bottom-left
        1.0f, 0.0f,  1.0f, 0.0f,  // bottom-right
        0.0f, 1.0f,  0.0f, 1.0f,  // top-left
        1.0f, 0.0f,  1.0f, 0.0f,  // bottom-right
        1.0f, 1.0f,  1.0f, 1.0f   // top-right
    };

    glGenVertexArrays(1, &m_quadVAO);
    glGenBuffers(1, &m_quadVBO);
    glGenBuffers(1, &m_instanceVBO);

    glBindVertexArray(m_quadVAO);

    // Quad VBO
    glBindBuffer(GL_ARRAY_BUFFER, m_quadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);

    // location 0: position
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);

    // location 1: texCoord
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));

    // Instance VBO
    glBindBuffer(GL_ARRAY_BUFFER, m_instanceVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(GlyphInstance) * 10000, nullptr, GL_DYNAMIC_DRAW);

    // location 2: offset (per instance)
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(GlyphInstance), (void*)0);
    glVertexAttribDivisor(2, 1);

    // location 3: glyphID (per instance)
    glEnableVertexAttribArray(3);
    glVertexAttribIPointer(3, 1, GL_UNSIGNED_INT, sizeof(GlyphInstance), (void*)(2 * sizeof(float)));
    glVertexAttribDivisor(3, 1);

    glBindVertexArray(0);

    // Create UBOs
    glGenBuffers(1, &m_glyphUBO);
    glBindBuffer(GL_UNIFORM_BUFFER, m_glyphUBO);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(m_glyphData), m_glyphData, GL_STATIC_DRAW);
    glBindBuffer(GL_UNIFORM_BUFFER, 0);

    glGenBuffers(1, &m_colorUBO);
    glBindBuffer(GL_UNIFORM_BUFFER, m_colorUBO);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(m_colors), m_colors, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_UNIFORM_BUFFER, 0);

    // Register UBOs
    m_renderer->registerUBO(m_glyphUBO, "GlyphData");
    m_renderer->registerUBO(m_colorUBO, "ColorPalette");
}

void TextRenderer::createShader() {
    std::string vs = R"(
        #version 330 core
        layout(location = 0) in vec2 aPos;
        layout(location = 1) in vec2 aTex;
        layout(location = 2) in vec2 iOffset;
        layout(location = 3) in uint iGlyphID;
        
        out vec2 vTexCoord;
        
        uniform CameraMatrices {
            mat4 projection;
            mat4 view;
        };
        
        uniform ScreenData {
            vec2 screenSize;
            vec2 invScreenSize;
        };
        
        struct Glyph {
            vec2 uvOffset;
            vec2 uvSize;
            vec2 size;
            vec2 bearing;
            vec3 padding;
            float advance;
        };
        
        uniform GlyphData {
            Glyph glyphs[95];
        };
        
        uniform vec2 uPosition;
        uniform float uScale;
        uniform uint uWorldSpace;
        
        void main() {
            Glyph g = glyphs[iGlyphID];
            
            vec2 pos = iOffset + vec2(g.bearing.x, -g.bearing.y) * uScale;
            vec2 size = g.size * uScale;
            
            vec2 vertPos = pos + aPos * size;
            
            if (uWorldSpace == 1u) {
                gl_Position = projection * view * vec4(uPosition + vertPos, 0.0, 1.0);
            } else {
                vec2 screenPos = uPosition + vertPos;
                vec2 ndc = screenPos * invScreenSize * 2.0 - 1.0;
                ndc.y = -ndc.y;
                gl_Position = vec4(ndc, 0.0, 1.0);
            }
            
            vTexCoord = g.uvOffset + aTex * g.uvSize;
        }
    )";

    std::string fs = R"(
        #version 330 core
        in vec2 vTexCoord;
        out vec4 FragColor;
        
        uniform sampler2D uAtlas;
        uniform uint uColorID;
        
        uniform ColorPalette {
            vec4 colors[8];
        };
        
        void main() {
            float alpha = texture(uAtlas, vTexCoord).r;
            FragColor = vec4(colors[uColorID].rgb, colors[uColorID].a * alpha);
        }
    )";

    m_shader = std::make_unique<Shader>(vs, fs);
    m_renderer->bindShaderUBOs(m_shader.get());
}

void TextRenderer::rebuildInstances(TextBox* box) {
    box->instances.clear();

    float x = 0.0f, y = 0.0f;

    for (char c : box->text) {
        if (c == ' ') {
            // Space - just advance
            int idx = ' ' - FIRST_CHAR;
            x += m_glyphData[idx].advance * box->scale;
            continue;
        }

        if (c == '\n') {
            // Line break - move down
            x = 0.0f;
            y -= m_lineHeight * box->scale;
            continue;
        }

        if (c < FIRST_CHAR || c >= FIRST_CHAR + GLYPH_COUNT) {
            continue;
        }

        int idx = c - FIRST_CHAR;

        GlyphInstance inst;
        inst.offset = glm::vec2(x, y);
        inst.glyphID = idx;
        inst.padding = 0;

        box->instances.push_back(inst);

        x += m_glyphData[idx].advance * box->scale;
    }

    box->dirty = false;
}

void TextRenderer::render() {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    m_shader->bind();
    m_shader->setInt("uAtlas", 0);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_atlasTexture);
    glBindVertexArray(m_quadVAO);

    for (auto& [name, group] : m_groups) {
        // Check group visibility
        if (!group->visible) continue;

        for (TextBox* box : group->textBoxes) {
            // Check text box visibility
            if (!box->visible) continue;

            if (box->dirty) {
                rebuildInstances(box);
            }

            if (box->instances.empty()) continue;

            m_shader->setVec2("uPosition", box->position);
            m_shader->setFloat("uScale", box->scale);
            m_shader->setInt("uColorID", box->colorID);
            m_shader->setInt("uWorldSpace", box->worldSpace ? 1 : 0);
            if (group->name == "EntityDebug") {
                std::cout << "Rendering '" << box->text << "' at " << box->position.x << "," << box->position.y
                    << " with " << box->instances.size() << " instances " << box->worldSpace << " worldspace" << std::endl;
            }
            glBindBuffer(GL_ARRAY_BUFFER, m_instanceVBO);
            glBufferSubData(GL_ARRAY_BUFFER, 0,
                box->instances.size() * sizeof(GlyphInstance),
                box->instances.data());

            glDrawArraysInstanced(GL_TRIANGLES, 0, 6, box->instances.size());
        }
    }

    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    m_shader->unbind();
}

TextGroup* TextRenderer::createGroup(const std::string& name) {
    auto group = std::make_unique<TextGroup>(name);
    TextGroup* ptr = group.get();
    m_groups[name] = std::move(group);
    return ptr;
}

TextGroup* TextRenderer::getGroup(const std::string& name) {
    auto it = m_groups.find(name);
    return (it != m_groups.end()) ? it->second.get() : nullptr;
}

void TextRenderer::deleteGroup(const std::string& name) {
    m_groups.erase(name);
}

TextBox* TextRenderer::addText(const std::string& groupName, const std::string& text,
    const glm::vec2& position, float scale,
    uint32_t colorID, bool worldSpace) {
    TextGroup* group = getGroup(groupName);
    if (!group) group = createGroup(groupName);

    TextBox* box = new TextBox();
    box->text = text;
    box->position = position;
    box->scale = scale;
    box->colorID = colorID;
    box->worldSpace = worldSpace;
	box->visible = true;
    group->textBoxes.push_back(box);
    return box;
}

void TextRenderer::updateText(TextBox* box, const std::string& text) {
    box->text = text;
    box->dirty = true;
}

void TextRenderer::setTextPosition(TextBox* box, const glm::vec2& position) {
    box->position = position;
}

void TextRenderer::setTextScale(TextBox* box, float scale) {
    box->scale = scale;
    box->dirty = true;
}

void TextRenderer::setTextColor(TextBox* box, uint32_t colorID) {
    box->colorID = colorID;
}

void TextRenderer::setTextVisible(TextBox* box, bool visible) {
    box->visible = visible;
}

void TextRenderer::setGroupVisible(const std::string& name, bool visible) {
    TextGroup* group = getGroup(name);
    if (group) {
        group->visible = visible;
    }
}

void TextRenderer::setColor(uint32_t index, const glm::vec4& color) {
    if (index < COLOR_COUNT) {
        m_colors[index] = color;
        glBindBuffer(GL_UNIFORM_BUFFER, m_colorUBO);
        glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(m_colors), m_colors);
        glBindBuffer(GL_UNIFORM_BUFFER, 0);
    }
}

glm::vec4 TextRenderer::getColor(uint32_t index) const {
    return (index < COLOR_COUNT) ? m_colors[index] : glm::vec4(1.0f);
}