#version 450

layout(location = 0) in vec3 fragColor;
layout(location = 1) in vec2 fragUV;
layout(location = 2) flat in float fragTextureIndex;
layout(location = 3) in float useBrushTexture;
layout(location = 4) flat in vec2 strokeOrientation;
layout(location = 5) flat in float curveAmount;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 1) uniform sampler2D brushTextures[5];

vec2 rotateAroundCenter(vec2 uv, vec2 orientation) {
    vec2 relative = uv - vec2(0.5);
    return vec2(orientation.x * relative.x - orientation.y * relative.y,
        orientation.y * relative.x + orientation.x * relative.y) + vec2(0.5);
}

void main() {
    vec3 color = fragColor;
    if (useBrushTexture > 0.5) {
        vec2 brushUV = rotateAroundCenter(fragUV, strokeOrientation);
        float x = brushUV.x;
        brushUV.y -= curveAmount * (x * x - x + 0.25);
        if (brushUV.x <= 0.0 || brushUV.x >= 1.0 ||
            brushUV.y <= 0.0 || brushUV.y >= 1.0) discard;
        int brushIndex = clamp(int(fragTextureIndex + 0.5), 0, 4);
        vec4 brush;
        switch (brushIndex) {
            case 0: brush = texture(brushTextures[0], brushUV); break;
            case 1: brush = texture(brushTextures[1], brushUV); break;
            case 2: brush = texture(brushTextures[2], brushUV); break;
            case 3: brush = texture(brushTextures[3], brushUV); break;
            default: brush = texture(brushTextures[4], brushUV); break;
        }
        float coverage = brush.r;
        if (coverage < 0.02) discard;
        color *= coverage;
    }
    outColor = vec4(color, 1.0);
}
