#include "Renderer.h"
#include "Shader.h"
#include <iostream>

Renderer* Renderer::s_instance = nullptr;

Renderer::Renderer(GLFWwindow* window, int width, int height)
    : m_window(window)
    , m_width(width)
    , m_height(height)
    , m_nextBindingPoint(0)
    , m_screenDataUBO(0) {

    s_instance = this;

    // Set initial viewport
    setViewport(0, 0, width, height);

    // Enable blending for 2D rendering
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Create screen data UBO
    createScreenDataUBO();
}

Renderer::~Renderer() {
    if (m_screenDataUBO) {
        glDeleteBuffers(1, &m_screenDataUBO);
    }
    s_instance = nullptr;
}

void Renderer::clear(float r, float g, float b, float a) {
    glClearColor(r, g, b, a);
    glClear(GL_COLOR_BUFFER_BIT);
}

void Renderer::setViewport(int x, int y, int width, int height) {
    glViewport(x, y, width, height);
}

void Renderer::onWindowResize(int width, int height) {
    m_width = width;
    m_height = height;
    setViewport(0, 0, width, height);
    updateScreenDataUBO();

    // Notify all registered callbacks
    for (auto& callback : m_resizeCallbacks) {
        callback(width, height);
    }
}

void Renderer::createScreenDataUBO() {
    glGenBuffers(1, &m_screenDataUBO);
    glBindBuffer(GL_UNIFORM_BUFFER, m_screenDataUBO);

    // Layout: vec2 screenSize, vec2 invScreenSize (std140 = 32 bytes)
    glBufferData(GL_UNIFORM_BUFFER, 32, nullptr, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_UNIFORM_BUFFER, 0);

    // Register with binding point 0
    registerUBO(m_screenDataUBO, "ScreenData");

    // Update with initial values
    updateScreenDataUBO();
}

void Renderer::updateScreenDataUBO() {
    glBindBuffer(GL_UNIFORM_BUFFER, m_screenDataUBO);

    float data[4] = {
        static_cast<float>(m_width),
        static_cast<float>(m_height),
        1.0f / static_cast<float>(m_width),
        1.0f / static_cast<float>(m_height)
    };

    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(data), data);
    glBindBuffer(GL_UNIFORM_BUFFER, 0);
}

// Static screen dimension access
int Renderer::getScreenWidth() {
    return s_instance ? s_instance->m_width : 0;
}

int Renderer::getScreenHeight() {
    return s_instance ? s_instance->m_height : 0;
}

glm::vec2 Renderer::getScreenDimensions() {
    if (s_instance) {
        return glm::vec2(s_instance->m_width, s_instance->m_height);
    }
    return glm::vec2(0.0f);
}

// Shader UBO binding
void Renderer::bindShaderUBOs(Shader* shader) {
    if (!shader || !shader->isValid()) {
        std::cerr << "Invalid shader passed to bindShaderUBOs" << std::endl;
        return;
    }

    const std::string& vertexSource = shader->getVertexSource();
    const std::string& fragmentSource = shader->getFragmentSource();
    std::string combinedSource = vertexSource + fragmentSource;

    GLuint shaderID = shader->getID();

    for (const auto& ubo : m_ubos) {
        // Check if UBO name exists in shader source
        std::string searchStr = "uniform " + ubo.name;
        if (combinedSource.find(searchStr) != std::string::npos) {
            GLuint blockIndex = glGetUniformBlockIndex(shaderID, ubo.name.c_str());
            if (blockIndex != GL_INVALID_INDEX) {
                glUniformBlockBinding(shaderID, blockIndex, ubo.bindingPoint);
                glBindBufferBase(GL_UNIFORM_BUFFER, ubo.bindingPoint, ubo.id);

                std::cout << "Bound UBO '" << ubo.name << "' to shader " << shaderID
                    << " at binding point " << ubo.bindingPoint << std::endl;
            }
        }
    }
}

// UBO management
void Renderer::registerUBO(GLuint uboID, const std::string& name) {
    UBOInfo info;
    info.id = uboID;
    info.name = name;
    info.bindingPoint = m_nextBindingPoint++;

    m_ubos.push_back(info);

    // Bind UBO to its binding point
    glBindBufferBase(GL_UNIFORM_BUFFER, info.bindingPoint, uboID);

    std::cout << "Registered UBO '" << name << "' with binding point "
        << info.bindingPoint << std::endl;
}

GLuint Renderer::getNextBindingPoint() {
    return m_nextBindingPoint;
}

// Screen resize callback registration
void Renderer::registerResizeCallback(std::function<void(int, int)> callback) {
    m_resizeCallbacks.push_back(callback);
}