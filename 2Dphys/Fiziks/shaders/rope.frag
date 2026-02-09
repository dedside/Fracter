#version 450 core

in vec2 texCoord;
in flat uint textureType;

out vec4 FragColor;

void main() {
    // Simple rope rendering based on texture coordinates
    vec4 ropeColor = vec4(0.6, 0.4, 0.2, 1.0); // Brown rope
    vec4 springColor = vec4(0.8, 0.8, 0.2, 1.0); // Yellow spring
    
    // Create rope texture pattern
    float pattern = sin(texCoord.x * 20.0) * 0.1 + 0.9;
    
    // Edge fade for rounded appearance
    float edgeFade = 1.0 - abs(texCoord.y - 0.5) * 2.0;
    edgeFade = smoothstep(0.0, 1.0, edgeFade);
    
    vec4 baseColor;
    if (textureType == 0u) { // ROPE_SEGMENT
        baseColor = ropeColor;
    } else { // SPRING_SEGMENT
        baseColor = springColor;
        // Add spring coil pattern
        pattern *= sin(texCoord.x * 40.0) * 0.2 + 0.8;
    }
    
    FragColor = vec4(1);
}
