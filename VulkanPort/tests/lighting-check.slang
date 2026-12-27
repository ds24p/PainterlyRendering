#include "../shaders/lighting.slang"

[[vk::binding(0, 0)]] StructuredBuffer<float4> inputs;
[[vk::binding(1, 0)]] RWStructuredBuffer<float4> results;

[shader("compute")]
[numthreads(1, 1, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    uint first = id.x * 24;
    SceneLighting lights;
    lights.ambient = inputs[first];
    float3 camera = inputs[first + 1].xyz;
    float3 position = inputs[first + 2].xyz;
    float3 normal = normalize(inputs[first + 3].xyz);
    float3 baseColor = inputs[first + 4].xyz;
    float intensity = inputs[first + 5].x;
    float power = inputs[first + 5].y;
    for (int i = 0; i < directionalLightCount; ++i)
    {
        lights.directional[i].directionToLight = inputs[first + 6 + 2 * i];
        lights.directional[i].weightedColor = inputs[first + 7 + 2 * i];
    }
    float3 diffuse, specular;
    calcLight(lights, camera, position, normal, intensity, power, diffuse, specular);
    results[id.x * 3] = float4(diffuse, calcLightAmount(lights, camera, position, normal, intensity, power));
    results[id.x * 3 + 1] = float4(specular, colorAmount(specular));
    results[id.x * 3 + 2] = float4(litStrokeColor(baseColor, diffuse, specular), 0);
}
