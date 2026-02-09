#include "UI.h"
#include "Renderer.h"
#include "Shader.h"
#include "Input.h"
#include "TextRenderer.h"
#include <iostream>

// Button implementation
void Button::handleClick(const glm::vec2& mousePos) {
    std::cout << "Button clicked: " << label << std::endl;
    if (onClick) {
        onClick();
    }
}

// Toggle implementation
void Toggle::handleClick(const glm::vec2& mousePos) {
    isOn = !isOn;
    std::cout << "Toggle clicked: " << label << " - " << (isOn ? "ON" : "OFF") << std::endl;
    if (onToggle) {
        onToggle(isOn);
    }
}

// Slider implementation
void Slider::update(float dt) {
    if (isDragging && Input::isMouseButtonDown(GLFW_MOUSE_BUTTON_LEFT)) {
        const glm::vec2* mousePos = Input::getMousePositionScreen();
        if (mousePos) {
            float localX = mousePos->x - position.x;
            value = glm::clamp(localX / size.x, 0.0f, 1.0f);

            if (onValueChange) {
                onValueChange(getMappedValue());
            }

            // Update value text
            if (valueText) {
                char buffer[32];
                snprintf(buffer, sizeof(buffer), "%.2f", getMappedValue());
                // Will be updated by Layout
            }
        }
    }
    else {
        isDragging = false;
    }
}

void Slider::handleClick(const glm::vec2& mousePos) {
    isDragging = true;

    float localX = mousePos.x - position.x;
    value = glm::clamp(localX / size.x, 0.0f, 1.0f);

    if (onValueChange) {
        onValueChange(getMappedValue());
    }
}

// Layout implementation
Layout::Layout(const std::string& name, TextRenderer* textRenderer)
    : m_name(name), m_active(false), m_textRenderer(textRenderer) {
}

Layout::~Layout() {
}

void Layout::activate() {
    m_active = true;
    // Show the text group when layout is activated
    m_textRenderer->setGroupVisible(m_name, true);
}

void Layout::deactivate() {
    m_active = false;
    // Hide the text group when layout is deactivated
    m_textRenderer->setGroupVisible(m_name, false);
}

Button* Layout::addButton(const glm::vec2& position, const glm::vec2& size,
    const glm::vec4& color, const std::string& label,
    std::function<void()> onClick) {
    auto button = std::make_unique<Button>();
    button->position = position;
    button->size = size;
    button->color = color;
    button->hoverColor = color * 1.2f;
    button->activeColor = color * 1.4f;
    button->label = label;
    button->onClick = onClick;

    // Create label text - position it with line height offset so baseline is visible
    float lineHeight = m_textRenderer->getLineHeight();
    glm::vec2 textPos = position + glm::vec2(10.0f, lineHeight * 0.5f * 0.5f);  // Scale 0.5, centered vertically
    button->labelText = m_textRenderer->addText(m_name, label, textPos, 0.5f, 0, false);

    Button* ptr = button.get();
    m_widgets.push_back(std::move(button));
    return ptr;
}

Toggle* Layout::addToggle(const glm::vec2& position, const glm::vec2& size,
    const glm::vec4& color, const std::string& label,
    bool initialState, std::function<void(bool)> onToggle) {
    auto toggle = std::make_unique<Toggle>();
    toggle->position = position;
    toggle->size = size;
    toggle->color = color;
    toggle->hoverColor = color * 1.2f;
    toggle->activeColor = glm::vec4(0.2f, 0.8f, 0.2f, 1.0f);
    toggle->label = label;
    toggle->isOn = initialState;
    toggle->onToggle = onToggle;

    // Create label text
    float lineHeight = m_textRenderer->getLineHeight();
    glm::vec2 textPos = position + glm::vec2(10.0f, lineHeight * 0.5f * 0.5f);
    toggle->labelText = m_textRenderer->addText(m_name, label, textPos, 0.5f, 0, false);

    Toggle* ptr = toggle.get();
    m_widgets.push_back(std::move(toggle));
    return ptr;
}

Slider* Layout::addSlider(const glm::vec2& position, const glm::vec2& size,
    const glm::vec4& color, const std::string& label,
    float minValue, float maxValue, float initialValue,
    std::function<void(float)> onValueChange) {
    auto slider = std::make_unique<Slider>();
    slider->position = position;
    slider->size = size;
    slider->color = color;
    slider->hoverColor = color * 1.2f;
    slider->activeColor = color * 1.4f;
    slider->label = label;
    slider->minValue = minValue;
    slider->maxValue = maxValue;
    slider->value = (initialValue - minValue) / (maxValue - minValue);
    slider->onValueChange = onValueChange;

    // Create label text
    float lineHeight = m_textRenderer->getLineHeight();
    glm::vec2 labelPos = position + glm::vec2(10.0f, -lineHeight * 0.5f * 0.5f);  // Above slider
    slider->labelText = m_textRenderer->addText(m_name, label, labelPos, 0.5f, 0, false);

    // Create value text
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "%.2f", initialValue);
    glm::vec2 valuePos = position + glm::vec2(size.x + 10.0f, lineHeight * 0.5f * 0.5f);
    slider->valueText = m_textRenderer->addText(m_name, buffer, valuePos, 0.5f, 0, false);

    Slider* ptr = slider.get();
    m_widgets.push_back(std::move(slider));
    return ptr;
}

void Layout::update(float dt) {
    if (!m_active) return;

    const glm::vec2* mousePos = Input::getMousePositionScreen();
    if (!mousePos) return;

    for (auto& widget : m_widgets) {
        if (!widget->visible || !widget->enabled) continue;

        // Check hover
        bool wasHovered = widget->hovered;
        widget->hovered = (mousePos->x >= widget->position.x &&
            mousePos->x <= widget->position.x + widget->size.x &&
            mousePos->y >= widget->position.y &&
            mousePos->y <= widget->position.y + widget->size.y);

        // Update widget
        widget->update(dt);

        // Update slider value text
        if (widget->type == WidgetType::Slider) {
            Slider* slider = static_cast<Slider*>(widget.get());
            if (slider->valueText) {
                char buffer[32];
                snprintf(buffer, sizeof(buffer), "%.2f", slider->getMappedValue());
                m_textRenderer->updateText(slider->valueText, buffer);
            }
        }
    }
}

void Layout::handleInput() {
    if (!m_active) return;

    if (Input::isMouseButtonPressed(GLFW_MOUSE_BUTTON_LEFT)) {
        const glm::vec2* mousePos = Input::getMousePositionScreen();
        if (!mousePos) return;

        for (auto& widget : m_widgets) {
            if (!widget->visible || !widget->enabled) continue;

            if (widget->hovered) {
                widget->handleClick(*mousePos);
            }
        }
    }
}

void Layout::render(Shader* shader) {
    if (!m_active) return;

    for (auto& widget : m_widgets) {
        if (!widget->visible) continue;

        glm::vec4 currentColor = widget->color;
        if (widget->hovered) {
            currentColor = widget->hoverColor;
        }

        // Special rendering for toggles and sliders
        if (widget->type == WidgetType::Toggle) {
            Toggle* toggle = static_cast<Toggle*>(widget.get());
            if (toggle->isOn) {
                currentColor = widget->activeColor;
            }
        }

        shader->setVec2("uPosition", widget->position);
        shader->setVec2("uSize", widget->size);
        shader->setVec4("uColor", currentColor);

        glDrawArrays(GL_TRIANGLES, 0, 6);

        // Render slider handle
        if (widget->type == WidgetType::Slider) {
            Slider* slider = static_cast<Slider*>(widget.get());
            float handleX = widget->position.x + slider->value * widget->size.x - 5.0f;
            glm::vec2 handlePos(handleX, widget->position.y - 5.0f);
            glm::vec2 handleSize(10.0f, widget->size.y + 10.0f);

            shader->setVec2("uPosition", handlePos);
            shader->setVec2("uSize", handleSize);
            shader->setVec4("uColor", glm::vec4(0.8f, 0.8f, 0.8f, 1.0f));

            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
    }
}

// UI implementation
UI::UI(Renderer* renderer)
    : m_renderer(renderer)
    , m_VAO(0), m_VBO(0) {

    m_textRenderer = std::make_unique<TextRenderer>(renderer, 48);

    createShader();
    setupBuffers();

    std::cout << "UI system initialized" << std::endl;
}

UI::~UI() {
    if (m_VAO) glDeleteVertexArrays(1, &m_VAO);
    if (m_VBO) glDeleteBuffers(1, &m_VBO);
}

void UI::createShader() {
    std::string vertexShader = R"(
        #version 330 core
        layout(location = 0) in vec2 aPos;
        
        uniform vec2 uPosition;
        uniform vec2 uSize;
        
        uniform ScreenData {
            vec2 screenSize;
            vec2 invScreenSize;
        };
        
        void main() {
            vec2 pixelPos = uPosition + aPos * uSize;
            vec2 ndc = (pixelPos * invScreenSize) * 2.0 - 1.0;
            ndc.y = -ndc.y;
            gl_Position = vec4(ndc, 0.0, 1.0);
        }
    )";

    std::string fragmentShader = R"(
        #version 330 core
        out vec4 FragColor;
        
        uniform vec4 uColor;
        
        void main() {
            FragColor = uColor;
        }
    )";

    m_shader = std::make_unique<Shader>(vertexShader, fragmentShader);
    m_renderer->bindShaderUBOs(m_shader.get());
}

void UI::setupBuffers() {
    float quadVertices[] = {
        0.0f, 1.0f,
        0.0f, 0.0f,
        1.0f, 0.0f,
        0.0f, 1.0f,
        1.0f, 0.0f,
        1.0f, 1.0f
    };

    glGenVertexArrays(1, &m_VAO);
    glGenBuffers(1, &m_VBO);

    glBindVertexArray(m_VAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

    glBindVertexArray(0);
}

void UI::update(float deltaTime) {
    for (auto& [name, layout] : m_layouts) {
        layout->update(deltaTime);
    }
}

void UI::handleInput() {
    for (auto& [name, layout] : m_layouts) {
        layout->handleInput();
    }
}

void UI::render() {
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Render widget backgrounds
    m_shader->bind();
    glBindVertexArray(m_VAO);

    for (auto& [name, layout] : m_layouts) {
        layout->render(m_shader.get());
    }

    glBindVertexArray(0);
    m_shader->unbind();

    // Render text on top
    m_textRenderer->render();
}

Layout* UI::createLayout(const std::string& name) {
    auto layout = std::make_unique<Layout>(name, m_textRenderer.get());

    // Create text group for this layout
    m_textRenderer->createGroup(name);

    Layout* ptr = layout.get();
    m_layouts[name] = std::move(layout);
    return ptr;
}

Layout* UI::getLayout(const std::string& name) {
    auto it = m_layouts.find(name);
    return (it != m_layouts.end()) ? it->second.get() : nullptr;
}

void UI::deleteLayout(const std::string& name) {
    m_textRenderer->deleteGroup(name);
    m_layouts.erase(name);
}