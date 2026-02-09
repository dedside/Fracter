#pragma once

#include <GL/glew.h>
#include <glm/glm.hpp>
#include <string>
#include <unordered_map>

class Shader {
public:
    // vertexInput and fragmentInput can be either:
    // - File paths (if ending with .vert or .frag)
    // - Direct source code (otherwise)
    Shader(const std::string& vertexInput, const std::string& fragmentInput);
    ~Shader();

    void bind() const;
    void unbind() const;

    // Uniform setters
    void setInt(const std::string& name, int value);
    void setFloat(const std::string& name, float value);
    void setVec2(const std::string& name, const glm::vec2& value);
    void setVec3(const std::string& name, const glm::vec3& value);
    void setVec4(const std::string& name, const glm::vec4& value);
    void setMat4(const std::string& name, const glm::mat4& value);

    // Getters
    GLuint getID() const { return m_programID; }
    const std::string& getVertexSource() const { return m_vertexSource; }
    const std::string& getFragmentSource() const { return m_fragmentSource; }
    bool isValid() const { return m_programID != 0; }

private:
    std::string loadShaderInput(const std::string& input);
    std::string readShaderFile(const std::string& filepath);
    bool isFilePath(const std::string& input);

    GLuint compileShader(const std::string& source, GLenum type);
    GLuint linkProgram(GLuint vertexShader, GLuint fragmentShader);

    GLint getUniformLocation(const std::string& name);

    GLuint m_programID;
    std::string m_vertexSource;
    std::string m_fragmentSource;

    // Cache uniform locations to avoid repeated glGetUniformLocation calls
    mutable std::unordered_map<std::string, GLint> m_uniformCache;
};