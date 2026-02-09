#version 450 core


in vec2 vTexCoord;
in vec4 vColor;

out vec4 FragColor;

uniform sampler2D textAtlas;

void main() {
    float alpha = texture(textAtlas, vTexCoord).r; // atlas is single-channel encoded in red
    // Pre-multiplied-like blending expectation: multiply color by sampled alpha
    FragColor = vec4(vColor.rgb,alpha);
//    FragColor = vec4(1.0);
    // Optionally discard low_alpha for crispness:
    // if (FragColor.a < 0.01) discard;
}
