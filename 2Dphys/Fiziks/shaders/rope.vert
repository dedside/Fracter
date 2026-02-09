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

// Rope segment buffer (binding point 3) - 2 vec4s per segment
layout (std430, binding = 3) buffer RopeSegmentBuffer {
    vec4 ropeSegmentData[]; // [i*2] = startEndPos (xy = start pos, zw = end pos)
                            // [i*2+1] = texture (x = texture type, yzw = unused)
};

out vec2 texCoord;
flat out uint textureType;

void main() {
    // Get rope segment data (2 vec4s per segment)
    vec4 startEndPos = ropeSegmentData[gl_InstanceID * 2];
    vec4 textureData = ropeSegmentData[gl_InstanceID * 2 + 1];
    
    // Extract data
    vec2 startPos = startEndPos.xy;
    vec2 endPos = startEndPos.zw;
    textureType = uint(textureData.x);
    
    // Calculate segment properties
    vec2 segmentVec = endPos - startPos;
    float length = length(segmentVec);
    
    // Handle zero-length segments
    vec2 direction = length > 0.001 ? normalize(segmentVec) : vec2(1.0, 0.0);
    vec2 perpendicular = vec2(-direction.y, direction.x);
    
    // Rope thickness
    float thickness = 2.0;
    
    // Transform quad vertex to rope segment
    vec2 localPos;
    if (aPos.x < 0.0) {
        // Left side of quad -> start of rope
        localPos = startPos + perpendicular * aPos.y * thickness;
        texCoord = vec2(0.0, (aPos.y + 1.0) * 0.5);
    } else {
        // Right side of quad -> end of rope
        localPos = endPos + perpendicular * aPos.y * thickness;
        texCoord = vec2(1.0, (aPos.y + 1.0) * 0.5);
    }
    
    gl_Position = view_projection * vec4(localPos, 0.0, 1.0);
}
