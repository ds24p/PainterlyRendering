struct PositionUniforms
{
    float4x4 model;
    float4x4 view;
    float4x4 projection;
};

[[vk::binding(0, 0)]] ConstantBuffer<PositionUniforms> uniforms;

struct VertexInput
{
    [[vk::location(0)]] float3 position : POSITION;
};

struct VertexOutput
{
    float4 position : SV_Position;
    [[vk::location(0)]] float3 viewPosition : TEXCOORD0;
};

[shader("vertex")]
VertexOutput main(VertexInput input)
{
    const float4 worldPosition = mul(uniforms.model, float4(input.position, 1.0));
    const float4 viewPosition = mul(uniforms.view, worldPosition);
    VertexOutput output;
    output.position = mul(uniforms.projection, viewPosition);
    output.viewPosition = viewPosition.xyz;
    return output;
}
