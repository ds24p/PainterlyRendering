#include "lighting.slang"

struct PreviewUniforms
{
    float4x4 model;
    float4x4 view;
    float4x4 projection;
    SceneLighting lighting;
    float4 cameraPosition;
    float4 specular;
};

[[vk::binding(0, 0)]] ConstantBuffer<PreviewUniforms> uniforms;

struct VertexInput
{
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float3 color : COLOR0;
    [[vk::location(2)]] float3 normal : NORMAL;
};

struct VertexOutput
{
    float4 position : SV_Position;
    [[vk::location(0)]] float3 color : COLOR0;
};

[shader("vertex")]
VertexOutput main(VertexInput input)
{
    float4 worldPosition = mul(uniforms.model, float4(input.position, 1.0));
    VertexOutput output;
    output.position = mul(uniforms.projection, mul(uniforms.view, worldPosition));
    output.color = input.color;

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
