#version 450 core

layout(location = 0) in vec2 aPos;      // quad pos in unit space (0..1)
layout(location = 1) in vec2 aTex;      // quad tex coord (0..1)

// per-instance attributes
layout(location = 2) in vec2 iOffset;
layout(location = 3) in float iGlyphIdx; // glyph index as float

layout(location = 4) in float iScale;    // size in pixels (w,h)
layout(location = 5) in uint iColorID;    // glyph color
layout(location = 6) in vec2 textPos;   // top-left pixel position
layout(location = 7) in uint winOrWorld;

out vec2 vTexCoord;
out vec4 vColor;

// Uniforms
#define GLYPH_COUNT 95 // 126 - 32 + 1

layout(std140) uniform CameraData {
    mat4 uProj;
    vec2 screenSize;
};


layout (std140) uniform ColorData {
    vec4 colors[8];
};

struct GlyphInfo {
    vec2 uvOffset;
    vec2 uvSize;
    vec2 size;
    vec2 bearing;
    vec3 padding; // std140 pad
    float advance;

};

layout(std140, binding = 3) uniform GlyphUBO {
    GlyphInfo glyphs[GLYPH_COUNT];
};

void main() {
    // Determine integer glyph index
    int glyphIdx = int(round(iGlyphIdx));

    // Fetch glyph info
    GlyphInfo g = glyphs[glyphIdx];
    vec2 offset = vec2(iOffset.x + g.bearing.x * iScale, -iOffset.y - (g.bearing.y - g.size.y) * iScale) ;
    // Compute final position in pixel space for this vertex
    // aPos in [0..1], iScale is pixel w,h
    vec2 scale = vec2(iScale * g.size.x, iScale * g.size.y);
   vec2 pos = textPos + offset;

    // Convert to normalized device coordinates (-1..1)
    if(winOrWorld == 0)
        {
            vec2 pixelPos = textPos + offset + aPos * scale;
            vec2 ndc = (pixelPos / screenSize) * 2.0 - 1.0;
            gl_Position = uProj * vec4(ndc, 0.0, 1.0);
        }
    else
        {
        vec2 pixelPos = vec2(pos.x,screenSize.y - pos.y)+ aPos * scale;
        vec2 ndc = (pixelPos / screenSize) * 2.0 - 1.0;
        gl_Position = vec4(ndc, 0.0, 1.0);
    }
    // Compute texture coordinate in atlas
    vTexCoord = g.uvOffset + aTex * g.uvSize;

    // Pass color
    vColor = colors[iColorID];
}
