#include "Camera.h"
#include "Renderer.h"
#include "Input.h"
#include <glm/gtc/matrix_transform.hpp>

Camera* Camera::s_instance = nullptr;

Camera::Camera(Renderer* renderer)
    : m_renderer(renderer)
    , m_position(0.0f, 0.0f)
    , m_zoom(1.0f)
    , m_moveSpeed(200.0f)
    , m_zoomSpeed(0.4f)
    , m_ubo(0)
    , m_matricesDirty(true) {

	s_instance = this;

    // Get initial screen dimensions from renderer
    m_screenWidth = renderer->getWidth();
    m_screenHeight = renderer->getHeight();

    // Register for screen resize notifications
    m_renderer->registerResizeCallback([this](int w, int h) {
        m_screenWidth = w;
        m_screenHeight = h;
        m_matricesDirty = true;
        });

    // Create UBO and register with renderer
    createUBO();

    // Initialize matrices
    updateMatrices();
    updateUBO();

    // Give Input access to camera matrices for world-space mouse coords
    Input::setCameraMatrices(&m_projectionMatrix, &m_viewMatrix);
}

Camera::~Camera() {
    if (m_ubo) {
        glDeleteBuffers(1, &m_ubo);
    }
}

void Camera::createUBO() {
    glGenBuffers(1, &m_ubo);
    glBindBuffer(GL_UNIFORM_BUFFER, m_ubo);

    // Allocate space for projection and view matrices (2 * mat4 = 128 bytes in std140)
    // Layout (std140):
    // mat4 projection (64 bytes)
    // mat4 view (64 bytes)
    glBufferData(GL_UNIFORM_BUFFER, 128, nullptr, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_UNIFORM_BUFFER, 0);

    // Register with renderer
    m_renderer->registerUBO(m_ubo, "CameraMatrices");
}

void Camera::update(float deltaTime) {
    // Update matrices if dirty
    if (m_matricesDirty) {
        updateMatrices();
        updateUBO();
        m_matricesDirty = false;
    }
}

void Camera::updateMatrices() {
    // World scale: 100 pixels = 1 world unit
    // At zoom 1.0, 1280x768 screen = 12.8x7.68 world units
    const float pixelsPerUnit = 100.0f;

    float halfWidth = (m_screenWidth / (2.0f * pixelsPerUnit)) / m_zoom;
    float halfHeight = (m_screenHeight / (2.0f * pixelsPerUnit)) / m_zoom;

    // Create orthographic projection with +Y up
    m_projectionMatrix = glm::ortho(
        -halfWidth, halfWidth,      // left, right
        -halfHeight, halfHeight,    // bottom, top
        -1.0f, 1.0f                 // near, far
    );

    // Create view matrix (camera transformation)
    m_viewMatrix = glm::mat4(1.0f);
    m_viewMatrix = glm::translate(m_viewMatrix, glm::vec3(-m_position.x, -m_position.y, 0.0f));
}

void Camera::updateUBO() {
    glBindBuffer(GL_UNIFORM_BUFFER, m_ubo);

    // Upload projection matrix (offset 0, 64 bytes)
    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(glm::mat4), &m_projectionMatrix[0][0]);

    // Upload view matrix (offset 64, 64 bytes)
    glBufferSubData(GL_UNIFORM_BUFFER, 64, sizeof(glm::mat4), &m_viewMatrix[0][0]);

    glBindBuffer(GL_UNIFORM_BUFFER, 0);
}

// Movement
void Camera::move(const glm::vec2& offset) {
    m_position += offset;
    m_matricesDirty = true;
}

void Camera::setPosition(const glm::vec2& position) {
    m_position = position;
    m_matricesDirty = true;
}

// Zoom
void Camera::zoom(float delta) {
    m_zoom += delta * m_zoomSpeed;

    // Clamp zoom to reasonable values
    if (m_zoom < 0.1f) m_zoom = 0.1f;
    if (m_zoom > 10.0f) m_zoom = 10.0f;

    m_matricesDirty = true;
}

void Camera::setZoom(float zoom) {
    m_zoom = zoom;

    // Clamp zoom
    if (m_zoom < 0.1f) m_zoom = 0.1f;
    if (m_zoom > 10.0f) m_zoom = 10.0f;

    m_matricesDirty = true;
}

glm::mat4 Camera::getProjectionMatrix() { return s_instance->m_projectionMatrix; }
glm::mat4 Camera::getViewMatrix() { return s_instance->m_viewMatrix; }
glm::mat4 Camera::getViewProjectionMatrix() { return s_instance->m_projectionMatrix * s_instance->m_viewMatrix; }
