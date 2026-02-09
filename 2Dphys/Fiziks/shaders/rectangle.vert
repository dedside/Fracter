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

// Unified transform buffer (binding point 0)
layout (std430, binding = 0) buffer TransformBuffer {
    vec4 transforms[]; // x,y = position, z = rotation, w = unused
};

// Rectangle data buffer (binding point 2) - 2 vec4s per rectangle
layout (std430, binding = 2) buffer RectangleDataBuffer {
    vec4 rectangleData[]; // [i*2] = transIdSize (x = transform index, yz = size, w = unused)
                          // [i*2+1] = color (xyz = color, w = unused)
};

out vec4 color;

void main() {
    // Get rectangle data (2 vec4s per rectangle)
    vec4 transIdSize = rectangleData[gl_InstanceID * 2];
    vec4 rectColor = rectangleData[gl_InstanceID * 2 + 1];
    
    // Extract data
    uint transformIndex = uint(transIdSize.x);
    vec2 size = transIdSize.yz;
    color = vec4(rectColor.xyz, 1.0);
    
    // Get transform data
    vec4 transformData = transforms[transformIndex];
    vec2 worldPosition = transformData.xy;
    float rotation = transformData.z;
    
    
    // Scale the quad vertices by rectangle size
    // Your quad vertices are [-0.5, 0.5], so multiply by size directly
    vec2 scaledPos = aPos * size;
    
    // Apply rotation if needed
    if (rotation != 0.0) {
        float cosR = cos(rotation);
        float sinR = sin(rotation);
        vec2 rotatedPos = vec2(
            scaledPos.x * cosR - scaledPos.y * sinR,
            scaledPos.x * sinR + scaledPos.y * cosR
        );
        scaledPos = rotatedPos;
    }
    
    // Translate to world position
    vec2 worldPos = scaledPos + worldPosition;
    
    // Apply camera transformation
    gl_Position = view_projection * vec4(worldPos, 0.0, 1.0);
}
