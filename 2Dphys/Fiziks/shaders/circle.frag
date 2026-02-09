#version 450 core

in vec2 fragPos;
in float radius;
in vec4 color;

out vec4 FragColor;

void main() {
    // Calculate distance from center
    float dist = length(fragPos);
    
    // Discard fragments outside circle
    if (dist > 0.5) {
        discard;
    }
    
    // Smooth edge anti-aliasing
    float alpha = 1.0 - smoothstep(0.95, 1.0, dist);
    
    FragColor = vec4(color.rgb, color.a * alpha);
}
