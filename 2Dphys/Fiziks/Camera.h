#pragma once

#include <GL/glew.h>
#include <glm/glm.hpp>

class Renderer;

class Camera {
public:
    Camera(Renderer* renderer);
    ~Camera();

    void update(float deltaTime);

    // Movement
    void move(const glm::vec2& offset);
    void setPosition(const glm::vec2& position);
    glm::vec2 getPosition() const { return m_position; }

    // Zoom
    void zoom(float delta);
    void setZoom(float zoom);
    float getZoom() const { return m_zoom; }

    // Speed settings
    void setMoveSpeed(float speed) { m_moveSpeed = speed; }
    float getMoveSpeed() const { return m_moveSpeed; }

    void setZoomSpeed(float speed) { m_zoomSpeed = speed; }
    float getZoomSpeed() const { return m_zoomSpeed; }

    // Matrix getters
    static glm::mat4 getProjectionMatrix();
    static glm::mat4 getViewMatrix();
    static glm::mat4 getViewProjectionMatrix();

private:
    void updateMatrices();
    void updateUBO();
    void createUBO();

    static Camera* s_instance;  // Static instance for global access
    Renderer* m_renderer;

    glm::vec2 m_position;
    float m_zoom;

    float m_moveSpeed;
    float m_zoomSpeed;

    int m_screenWidth;
    int m_screenHeight;

    glm::mat4 m_projectionMatrix;
    glm::mat4 m_viewMatrix;

    GLuint m_ubo;
    bool m_matricesDirty;  // Track if matrices need updating
};