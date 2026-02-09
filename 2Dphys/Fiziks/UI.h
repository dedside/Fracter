#pragma once
#include <GL/glew.h>
#include <glm/glm.hpp>
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <unordered_map>

class Renderer;
class Shader;
class TextRenderer;
class TextBox;

enum class WidgetType {
    Button,
    Toggle,
    Slider
};

struct Widget {
    WidgetType type;
    glm::vec2 position;
    glm::vec2 size;
    glm::vec4 color;
    glm::vec4 hoverColor;
    glm::vec4 activeColor;
    std::string label;
    bool visible;
    bool enabled;
    bool hovered;

    TextBox* labelText;

    Widget() : type(WidgetType::Button), position(0.0f), size(0.0f)
        , color(0.5f, 0.5f, 0.5f, 1.0f)
        , hoverColor(0.6f, 0.6f, 0.6f, 1.0f)
        , activeColor(0.7f, 0.7f, 0.7f, 1.0f)
        , visible(true), enabled(true), hovered(false)
        , labelText(nullptr) {}

    virtual ~Widget() = default;
    virtual void update(float dt) {}
    virtual void handleClick(const glm::vec2& mousePos) {}
    virtual void render(Shader* shader) {}
};

struct Button : public Widget {
    std::function<void()> onClick;

    Button() { type = WidgetType::Button; }
    void handleClick(const glm::vec2& mousePos) override;
};

struct Toggle : public Widget {
    bool isOn;
    std::function<void(bool)> onToggle;

    Toggle() : isOn(false) { type = WidgetType::Toggle; }
    void handleClick(const glm::vec2& mousePos) override;
};

struct Slider : public Widget {
    float value;        // 0.0 to 1.0
    float minValue;
    float maxValue;
    bool isDragging;
    TextBox* valueText;

    std::function<void(float)> onValueChange;

    Slider() : value(0.5f), minValue(0.0f), maxValue(1.0f)
        , isDragging(false), valueText(nullptr) {
        type = WidgetType::Slider;
    }

    void update(float dt) override;
    void handleClick(const glm::vec2& mousePos) override;
    float getMappedValue() const { return minValue + value * (maxValue - minValue); }
};

class Layout {
public:
    Layout(const std::string& name, TextRenderer* textRenderer);
    ~Layout();

    void activate();
    void deactivate();
    bool isActive() const { return m_active; }

    // Widget creation
    Button* addButton(const glm::vec2& position, const glm::vec2& size,
        const glm::vec4& color, const std::string& label,
        std::function<void()> onClick);

    Toggle* addToggle(const glm::vec2& position, const glm::vec2& size,
        const glm::vec4& color, const std::string& label,
        bool initialState, std::function<void(bool)> onToggle);

    Slider* addSlider(const glm::vec2& position, const glm::vec2& size,
        const glm::vec4& color, const std::string& label,
        float minValue, float maxValue, float initialValue,
        std::function<void(float)> onValueChange);

    void update(float dt);
    void render(Shader* shader);
    void handleInput();

private:
    std::string m_name;
    bool m_active;
    TextRenderer* m_textRenderer;
    std::vector<std::unique_ptr<Widget>> m_widgets;
};

class UI {
public:
    UI(Renderer* renderer);
    ~UI();

    void update(float deltaTime);
    void render();
    void handleInput();  // Call during processInput, before Input::update()

    // Layout management
    Layout* createLayout(const std::string& name);
    Layout* getLayout(const std::string& name);
    void deleteLayout(const std::string& name);

    // Text rendering access
    TextRenderer* getTextRenderer() { return m_textRenderer.get(); }

private:
    void createShader();
    void setupBuffers();

    Renderer* m_renderer;
    std::unique_ptr<Shader> m_shader;
    std::unique_ptr<TextRenderer> m_textRenderer;

    GLuint m_VAO, m_VBO;

    std::unordered_map<std::string, std::unique_ptr<Layout>> m_layouts;
};