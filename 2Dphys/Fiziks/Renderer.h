#pragma once

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>
#include <functional>

class Shader;

struct UBOInfo {
    GLuint id;
    GLuint bindingPoint;
    std::string name;
};

class Renderer {
public:
    Renderer(GLFWwindow* window, int width, int height);
    ~Renderer();

    void clear(float r = 0.0f, float g = 0.0f, float b = 0.0f, float a = 1.0f);
    void setViewport(int x, int y, int width, int height);
    void onWindowResize(int width, int height);

    // Shader management
    void bindShaderUBOs(Shader* shader);  // Automatically bind registered UBOs to shader

    // UBO management
    void registerUBO(GLuint uboID, const std::string& name);
    GLuint getNextBindingPoint();

    // Screen resize callback registration
    void registerResizeCallback(std::function<void(int, int)> callback);

    // Static screen dimension access (always current)
    static int getScreenWidth();
    static int getScreenHeight();
    static glm::vec2 getScreenDimensions();

    // Instance getters
    int getWidth() const { return m_width; }
    int getHeight() const { return m_height; }
    GLFWwindow* getWindow() const { return m_window; }

private:
    void createScreenDataUBO();
    void updateScreenDataUBO();

    GLFWwindow* m_window;
    int m_width;
    int m_height;

    std::vector<UBOInfo> m_ubos;
    GLuint m_nextBindingPoint;

    GLuint m_screenDataUBO;  // UBO for screen dimensions

    std::vector<std::function<void(int, int)>> m_resizeCallbacks;

    // Static instance for screen dimension access
    static Renderer* s_instance;
};