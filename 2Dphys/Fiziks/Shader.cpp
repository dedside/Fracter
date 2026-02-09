#include "Shader.h"
#include <fstream>
#include <sstream>
#include <iostream>

Shader::Shader(const std::string& vertexInput, const std::string& fragmentInput)
    : m_programID(0) {

    // Load vertex shader (from file or direct source)
    m_vertexSource = loadShaderInput(vertexInput);

    // Load fragment shader (from file or direct source)
    m_fragmentSource = loadShaderInput(fragmentInput);

    if (m_vertexSource.empty() || m_fragmentSource.empty()) {
        std::cerr << "Failed to load shader sources" << std::endl;
        return;
    }

    // Compile shaders
    GLuint vertexShader = compileShader(m_vertexSource, GL_VERTEX_SHADER);
    GLuint fragmentShader = compileShader(m_fragmentSource, GL_FRAGMENT_SHADER);

    if (vertexShader == 0 || fragmentShader == 0) {
        if (vertexShader) glDeleteShader(vertexShader);
        if (fragmentShader) glDeleteShader(fragmentShader);
        return;
    }

    // Link program
    m_programID = linkProgram(vertexShader, fragmentShader);

    // Clean up shaders (no longer needed after linking)
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    if (m_programID != 0) {
        std::cout << "Shader created successfully (ID: " << m_programID << ")" << std::endl;
    }
}

Shader::~Shader() {
    if (m_programID) {
        glDeleteProgram(m_programID);
    }
}

std::string Shader::loadShaderInput(const std::string& input) {
    if (isFilePath(input)) {
        // Input is a file path, read from file
        return readShaderFile(input);
    }
    else {
        // Input is direct source code
        return input;
    }
}

bool Shader::isFilePath(const std::string& input) {
    // Check if string ends with .vert or .frag
    size_t len = input.length();

    if (len >= 5) {
        std::string ext = input.substr(len - 5);
        if (ext == ".vert" || ext == ".frag") {
            return true;
        }
    }

    return false;
}

std::string Shader::readShaderFile(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        std::cerr << "Failed to open shader file: " << filepath << std::endl;
        return "";
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

GLuint Shader::compileShader(const std::string& source, GLenum type) {
    GLuint shader = glCreateShader(type);
    const char* src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    // Check compilation errors
    GLint success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        GLchar infoLog[512];
        glGetShaderInfoLog(shader, 512, nullptr, infoLog);
        const char* shaderType = (type == GL_VERTEX_SHADER) ? "Vertex" : "Fragment";
        std::cerr << shaderType << " shader compilation error: " << infoLog << std::endl;
        return 0;
    }

    return shader;
}

GLuint Shader::linkProgram(GLuint vertexShader, GLuint fragmentShader) {
    GLuint program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);

    // Check linking errors
    GLint success;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success) {
        GLchar infoLog[512];
        glGetProgramInfoLog(program, 512, nullptr, infoLog);
        std::cerr << "Shader linking error: " << infoLog << std::endl;
        return 0;
    }

    return program;
}

void Shader::bind() const {
    glUseProgram(m_programID);
}

void Shader::unbind() const {
    glUseProgram(0);
}

GLint Shader::getUniformLocation(const std::string& name) {
    // Check cache first
    auto it = m_uniformCache.find(name);
    if (it != m_uniformCache.end()) {
        return it->second;
    }

    // Get location and cache it
    GLint location = glGetUniformLocation(m_programID, name.c_str());
    if (location == -1) {
        std::cerr << "Warning: uniform '" << name << "' not found in shader" << std::endl;
    }
    m_uniformCache[name] = location;

    return location;
}

// Uniform setters
void Shader::setInt(const std::string& name, int value) {
    glUniform1i(getUniformLocation(name), value);
}

void Shader::setFloat(const std::string& name, float value) {
    glUniform1f(getUniformLocation(name), value);
}

void Shader::setVec2(const std::string& name, const glm::vec2& value) {
    glUniform2f(getUniformLocation(name), value.x, value.y);
}

void Shader::setVec3(const std::string& name, const glm::vec3& value) {
    glUniform3f(getUniformLocation(name), value.x, value.y, value.z);
}

void Shader::setVec4(const std::string& name, const glm::vec4& value) {
    glUniform4f(getUniformLocation(name), value.x, value.y, value.z, value.w);
}

void Shader::setMat4(const std::string& name, const glm::mat4& value) {
    glUniformMatrix4fv(getUniformLocation(name), 1, GL_FALSE, &value[0][0]);
}