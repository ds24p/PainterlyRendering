#include "lighting.slang"

struct PreviewUniforms
{
    float4x4 model;
    float4x4 view;
    float4x4 projection;
    SceneLighting lighting;
    float4 cameraPosition;
    float4 specular;
    float4 renderSettings;
};

[[vk::binding(0, 0)]] ConstantBuffer<PreviewUniforms> uniforms;

struct VertexInput
{
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float3 color : COLOR0;
    [[vk::location(2)]] float3 normal : NORMAL;
    [[vk::location(3)]] float2 uv : TEXCOORD0;
    [[vk::location(4)]] float textureIndex : TEXCOORD1;
    [[vk::location(5)]] float strokeSize : TEXCOORD2;
};

struct VertexOutput
{
    float4 position : SV_Position;
    [[vk::location(0)]] float3 color : COLOR0;
    [[vk::location(1)]] float2 uv : TEXCOORD0;
    [[vk::location(2)]] nointerpolation float textureIndex : TEXCOORD1;
    [[vk::location(3)]] float useBrushTexture : TEXCOORD2;
};

[shader("vertex")]
VertexOutput main(VertexInput input)
{
    float4 worldPosition = mul(uniforms.model, float4(input.position, 1.0));
    VertexOutput output;
    float4 clipPosition = mul(uniforms.projection, mul(uniforms.view, worldPosition));
    if (uniforms.specular.z > 0.5 && input.strokeSize > 0.0)
    {
        float3 objectNormal = normalize(input.normal);
        float3 reference = abs(objectNormal.y) < 0.9
            ? float3(0.0, 1.0, 0.0) : float3(1.0, 0.0, 0.0);
        float3 objectTangent = normalize(cross(reference, objectNormal));
        float3 worldTangent = normalize(mul(uniforms.model, float4(objectTangent, 0.0)).xyz);
        float4 tangentClip = mul(uniforms.projection,
            mul(uniforms.view, float4(worldPosition.xyz + worldTangent, 1.0)));
        float2 tangentDirection = tangentClip.xy / tangentClip.w - clipPosition.xy / clipPosition.w;
        tangentDirection = dot(tangentDirection, tangentDirection) > 1e-12
            ? normalize(tangentDirection) : float2(1.0, 0.0);
        // Keep the triangle winding consistent with the pipeline's back-face culling.
        float2 bitangentDirection = float2(tangentDirection.y, -tangentDirection.x);
        float2 corner = input.uv * 2.0 - 1.0;
        float2 halfSizePixels = input.strokeSize * uniforms.renderSettings.y /
            max(clipPosition.w, 1e-4) * float2(0.75, 0.22);
        float2 pixelOffset = tangentDirection * corner.x * halfSizePixels.x +
            bitangentDirection * corner.y * halfSizePixels.y;
        clipPosition.xy += pixelOffset * (2.0 / uniforms.renderSettings.xy) * clipPosition.w;
    }
    output.position = clipPosition;
    output.color = input.color;
    output.uv = input.uv;
    output.textureIndex = input.textureIndex;
    output.useBrushTexture = uniforms.specular.z;

    // The startup cube has no normals and retains its existing vertex colors.
    if (dot(input.normal, input.normal) > 0.0)
    {
        float3 worldNormal = normalize(mul(uniforms.model, float4(input.normal, 0.0)).xyz);
        float3 diffuse, specular;
        calcLight(uniforms.lighting, uniforms.cameraPosition.xyz, worldPosition.xyz, worldNormal,
            uniforms.specular.x, uniforms.specular.y, diffuse, specular);
        output.color = litStrokeColor(input.color, diffuse, specular);
    }
    return output;
}
