  #version 330 core

uniform vec4 color;  // Rectangle color

in vec2 uv;
out vec4 FragColor;

void main() {
    // Simply output the uniform color
    FragColor = vec4(color);
    
//    Optional: Add a border effect using UV coordinates
    float border = 0.01;
    if (uv.x > 1.0 - border || 
        uv.y < border) {
        FragColor.xyz = FragColor.xyz - vec3(0.3) ; // Black border
    }
    if (uv.x < border || uv.y > 1.0 - border) {
        FragColor.xyz = FragColor.xyz + vec3(0.3) ; // Black border
    }

}