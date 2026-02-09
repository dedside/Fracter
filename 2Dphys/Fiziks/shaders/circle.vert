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

// Circle data buffer (binding point 1) - 2 vec4s per circle
layout (std430, binding = 1) buffer CircleDataBuffer {
    vec4 circleData[]; // [i*2] = transIdRadius (x = transform index, y = radius, zw = unused)
                       // [i*2+1] = color (xyz = color, w = unused)
};

// Manual position override uniform
uniform vec2 manualPos;
uniform bool useManualPos; // Flag to enable/disable manual positioning

out vec2 fragPos;
out float radius;
out vec4 color;

void main() {
    // Get circle data (2 vec4s per circle)
    vec4 transIdRadius = circleData[gl_InstanceID * 2];
    vec4 circleColor = circleData[gl_InstanceID * 2 + 1];
    
    // Extract data
    uint transformIndex = uint(transIdRadius.x);
    radius = transIdRadius.y;
    color = vec4(circleColor.xyz, 1.0);
    
    // Get transform data
    vec4 transformData = transforms[transformIndex];
    vec2 originalPosition = transformData.xy;
    float rotation = transformData.z;
    
    // Scale the quad vertices by radius first
    vec2 scaledPos = aPos * radius * 2;
    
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
    vec2 worldPos = scaledPos + transformData.xy;
    
    // Apply camera transformation
    gl_Position = view_projection * vec4(worldPos, 0.0, 1.0);
    
    // Pass fragment position for distance calculation
    fragPos = aPos;
}
