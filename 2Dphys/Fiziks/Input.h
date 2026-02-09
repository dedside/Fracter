#pragma once

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <unordered_map>

// Input system tracks keyboard and mouse states using current/previous frame comparison
// Call update() once per frame AFTER glfwPollEvents() to swap frame states
// 
// Usage:
//   glfwPollEvents();           // Process OS events (updates current state via callbacks)
//   input->update();            // Update states and mouse world position
//   if (Input::isKeyPressed(GLFW_KEY_SPACE)) { jump(); }

class Input {
public:
    Input(GLFWwindow* window, class Renderer* renderer);
    ~Input();

    // Call once per frame after glfwPollEvents() to update state transitions
    void update();

    // Called by Renderer on window resize
    void onScreenResize(int width, int height);

    // Static keyboard queries
    static bool isKeyPressed(int key);   // True only on the frame key was pressed
    static bool isKeyDown(int key);      // True while key is held
    static bool isKeyReleased(int key);  // True only on the frame key was released

    // Static mouse button queries
    static bool isMouseButtonPressed(int button);
    static bool isMouseButtonDown(int button);
    static bool isMouseButtonReleased(int button);

    // Static mouse position access (returns pointers to always-current values)
    static const glm::vec2* getMousePositionScreen();  // Screen space (pixels, Y+ down from top-left)
    static const glm::vec2* getMousePositionWorld();   // World space (units, Y+ up)
    static glm::vec2 getMouseDelta();

    // Static mouse scroll
    static float getScrollDelta();

    // Camera matrix setup (called by Camera)
    static void setCameraMatrices(glm::mat4* projection, glm::mat4* view);

    // Static callbacks for GLFW (registered in constructor)
    static void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
    static void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
    static void cursorPosCallback(GLFWwindow* window, double xpos, double ypos);
    static void scrollCallback(GLFWwindow* window, double xoffset, double yoffset);

private:
    enum KeyState {
        KEY_UP = 0,
        KEY_PRESSED = 1,
        KEY_DOWN = 2,
        KEY_RELEASED = 3
    };

    GLFWwindow* m_window;

    std::unordered_map<int, KeyState> m_keys;
    std::unordered_map<int, KeyState> m_mouseButtons;

    glm::vec2 m_mousePositionScreen;    // Screen space (pixels, Y+ down from top-left)
    glm::vec2 m_mousePositionWorld;     // World space (units, Y+ up)
    glm::vec2 m_lastMousePositionScreen;
    glm::vec2 m_mouseDelta;

    int m_screenWidth;
    int m_screenHeight;

    float m_scrollDelta;

    static Input* s_instance;
    static glm::mat4* s_projectionMatrix;
    static glm::mat4* s_viewMatrix;

    void updateMouseWorldPosition();
};