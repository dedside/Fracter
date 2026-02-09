#include "Input.h"
#include "Renderer.h"
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>

// Initialize static instance pointer
Input* Input::s_instance = nullptr;
glm::mat4* Input::s_projectionMatrix = nullptr;
glm::mat4* Input::s_viewMatrix = nullptr;

Input::Input(GLFWwindow* window, Renderer* renderer)
    : m_window(window)
    , m_mousePositionScreen(0.0f, 0.0f)
    , m_mousePositionWorld(0.0f, 0.0f)
    , m_lastMousePositionScreen(0.0f, 0.0f)
    , m_mouseDelta(0.0f, 0.0f)
    , m_screenWidth(0)
    , m_screenHeight(0)
    , m_scrollDelta(0.0f) {

    // Set this as the static instance
    s_instance = this;

    // Register GLFW callbacks
    glfwSetKeyCallback(m_window, keyCallback);
    glfwSetMouseButtonCallback(m_window, mouseButtonCallback);
    glfwSetCursorPosCallback(m_window, cursorPosCallback);
    glfwSetScrollCallback(m_window, scrollCallback);

    // Get initial mouse position
    double xpos, ypos;
    glfwGetCursorPos(m_window, &xpos, &ypos);
    m_mousePositionScreen = glm::vec2(static_cast<float>(xpos), static_cast<float>(ypos));
    m_lastMousePositionScreen = m_mousePositionScreen;

    // Register with Renderer for screen resize notifications
    if (renderer) {
        renderer->registerResizeCallback([this](int w, int h) {
            onScreenResize(w, h);
            });

        // Get initial screen dimensions
        onScreenResize(renderer->getWidth(), renderer->getHeight());
    }

    std::cout << "Input initialized" << std::endl;
}

Input::~Input() {
    s_instance = nullptr;
}

void Input::update() {
    // Calculate mouse delta
    m_mouseDelta = m_mousePositionScreen - m_lastMousePositionScreen;
    m_lastMousePositionScreen = m_mousePositionScreen;

    // Update world space mouse position
    updateMouseWorldPosition();

    // Reset per-frame scroll delta
    m_scrollDelta = 0.0f;

    // Transition key states
    for (auto it = m_keys.begin(); it != m_keys.end();) {
        if (it->second == KEY_PRESSED) {
            it->second = KEY_DOWN;
            ++it;
        }
        else if (it->second == KEY_RELEASED) {
            it = m_keys.erase(it);
        }
        else {
            ++it;
        }
    }

    // Transition mouse button states
    for (auto it = m_mouseButtons.begin(); it != m_mouseButtons.end();) {
        if (it->second == KEY_PRESSED) {
            it->second = KEY_DOWN;
            ++it;
        }
        else if (it->second == KEY_RELEASED) {
            it = m_mouseButtons.erase(it);
        }
        else {
            ++it;
        }
    }
}

void Input::onScreenResize(int width, int height) {
    m_screenWidth = width;
    m_screenHeight = height;
    updateMouseWorldPosition();
}

// Static keyboard queries
bool Input::isKeyPressed(int key) {
    if (!s_instance) return false;
    auto it = s_instance->m_keys.find(key);
    return it != s_instance->m_keys.end() && it->second == KEY_PRESSED;
}

bool Input::isKeyDown(int key) {
    if (!s_instance) return false;
    auto it = s_instance->m_keys.find(key);
    return it != s_instance->m_keys.end() && (it->second == KEY_DOWN || it->second == KEY_PRESSED);
}

bool Input::isKeyReleased(int key) {
    if (!s_instance) return false;
    auto it = s_instance->m_keys.find(key);
    return it != s_instance->m_keys.end() && it->second == KEY_RELEASED;
}

// Static mouse button queries
bool Input::isMouseButtonPressed(int button) {
    if (!s_instance) return false;
    auto it = s_instance->m_mouseButtons.find(button);
    return it != s_instance->m_mouseButtons.end() && it->second == KEY_PRESSED;
}

bool Input::isMouseButtonDown(int button) {
    if (!s_instance) return false;
    auto it = s_instance->m_mouseButtons.find(button);
    return it != s_instance->m_mouseButtons.end() && (it->second == KEY_DOWN || it->second == KEY_PRESSED);
}

bool Input::isMouseButtonReleased(int button) {
    if (!s_instance) return false;
    auto it = s_instance->m_mouseButtons.find(button);
    return it != s_instance->m_mouseButtons.end() && it->second == KEY_RELEASED;
}

// Static mouse position (returns pointers to always-current values)
const glm::vec2* Input::getMousePositionScreen() {
    if (!s_instance) return nullptr;
    return &s_instance->m_mousePositionScreen;
}

const glm::vec2* Input::getMousePositionWorld() {
    if (!s_instance) return nullptr;
    return &s_instance->m_mousePositionWorld;
}

void Input::updateMouseWorldPosition() {
    if (!s_projectionMatrix || !s_viewMatrix || m_screenWidth == 0 || m_screenHeight == 0) {
        m_mousePositionWorld = glm::vec2(0.0f);
        return;
    }

    // Convert screen to NDC
    // Screen: (0,0) top-left, Y+ down
    // NDC: (-1,-1) bottom-left, Y+ up
    glm::vec2 ndc;
    ndc.x = (m_mousePositionScreen.x / m_screenWidth) * 2.0f - 1.0f;
    ndc.y = 1.0f - (m_mousePositionScreen.y / m_screenHeight) * 2.0f;

    // Transform to world space
    glm::mat4 invVP = glm::inverse((*s_projectionMatrix) * (*s_viewMatrix));
    glm::vec4 worldPos = invVP * glm::vec4(ndc.x, ndc.y, 0.0f, 1.0f);

    m_mousePositionWorld = glm::vec2(worldPos.x, worldPos.y);
}

glm::vec2 Input::getMouseDelta() {
    if (!s_instance) return glm::vec2(0.0f);
    return s_instance->m_mouseDelta;
}

// Static mouse scroll
float Input::getScrollDelta() {
    if (!s_instance) return 0.0f;
    return s_instance->m_scrollDelta;
}

// Camera matrix setup
void Input::setCameraMatrices(glm::mat4* projection, glm::mat4* view) {
    s_projectionMatrix = projection;
    s_viewMatrix = view;
}

// Static GLFW callbacks
void Input::keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (!s_instance) return;

    if (action == GLFW_PRESS) {
        s_instance->m_keys[key] = KEY_PRESSED;
    }
    else if (action == GLFW_RELEASE) {
        auto it = s_instance->m_keys.find(key);
        if (it != s_instance->m_keys.end()) {
            it->second = KEY_RELEASED;
        }
    }
}

void Input::mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    if (!s_instance) return;

    if (action == GLFW_PRESS) {
        s_instance->m_mouseButtons[button] = KEY_PRESSED;
    }
    else if (action == GLFW_RELEASE) {
        auto it = s_instance->m_mouseButtons.find(button);
        if (it != s_instance->m_mouseButtons.end()) {
            it->second = KEY_RELEASED;
        }
    }
}

void Input::cursorPosCallback(GLFWwindow* window, double xpos, double ypos) {
    if (!s_instance) return;
    s_instance->m_mousePositionScreen = glm::vec2(static_cast<float>(xpos), static_cast<float>(ypos));
}

void Input::scrollCallback(GLFWwindow* window, double xoffset, double yoffset) {
    if (!s_instance) return;
    s_instance->m_scrollDelta = static_cast<float>(yoffset);
}