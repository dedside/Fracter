   #version 330 core
layout (location = 0) in vec4 aPos;
layout (location = 1) in vec2 instancePos;
layout (location = 2) in vec2 instanceSize;
layout (location = 3) in int instanceColorID;


layout (std140) uniform ColorData {
    vec4 colors[8];
};
      
layout(std140) uniform CameraData {
    mat4 uProj;
    vec2 screenSize;
};
        flat out vec4 color;
        
        void main()
        {
   
          // Convert from pixel coordinates to normalized device coordinates
            vec2 pixelCoord = instancePos + aPos.zw * instanceSize;
            pixelCoord.y = screenSize.y - pixelCoord.y;
            // Convert to NDC [-1, 1] with Y flipped (OpenGL coordinates)
            vec2 ndc;
            ndc = (pixelCoord / screenSize) * 2.0 - 1.0;

            gl_Position = vec4(ndc, 0.0, 1.0);
            color = colors[instanceColorID];
        }