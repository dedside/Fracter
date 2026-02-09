#version 330 core

layout(location = 0) in vec4 aPos;  // Vertex coordinates in quad space (0 to 1)

uniform vec2 pos;        // Position in pixels (bottom-left corner)
uniform vec2 size;       // Size in pixels


layout(std140) uniform CameraData {
    mat4 uProj;
    vec2 screenSize;
};

out vec2 uv;  // Pass UV coordinates to fragment shader
void main() {

// Convert from pixel coordinates to normalized device coordinates
        vec2 pixelCoord = pos + aPos.xy * size;
        // Convert to NDC [-1, 1] with Y flipped (OpenGL coordinates)
        vec2 ndc;
        ndc = (pixelCoord / screenSize) * 2.0 - 1.0;
// Pass UV coordinates (aPos is already 0-1)
        gl_Position = vec4(ndc, 0.0, 1.0);
    uv = aPos.zw;
}