#version 450 core

layout (location = 0) in vec2 aPos;

layout (std140, binding = 0) uniform CameraMatrices {
    mat4 view;
    mat4 projection;
    mat4 view_projection;
    vec2 position;
    float zoom;
    float _padding;
};

uniform vec4 lineColor = vec4(1.0, 1.0, 1.0, 1.0);

out vec4 color;

void main() {
    gl_Position = view_projection * vec4(aPos, 0.0, 1.0);
    color = lineColor;
}
