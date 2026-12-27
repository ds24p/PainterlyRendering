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
    float4 cameraRight;
    float4 cameraUp;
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
    [[vk::location(6)]] float curveFactor : TEXCOORD3;
    [[vk::location(7)]] float enableRotation : TEXCOORD4;
};

struct VertexOutput
{
    float4 position : SV_Position;
    [[vk::location(0)]] float3 color : COLOR0;
    [[vk::location(1)]] float2 uv : TEXCOORD0;
    [[vk::location(2)]] nointerpolation float textureIndex : TEXCOORD1;
    [[vk::location(3)]] float useBrushTexture : TEXCOORD2;
    [[vk::location(4)]] nointerpolation float2 strokeOrientation : TEXCOORD3;
    [[vk::location(5)]] nointerpolation float curveAmount : TEXCOORD4;
    [[vk::location(6)]] nointerpolation float2 depthUV : TEXCOORD5;
    [[vk::location(7)]] nointerpolation float strokeViewZ : TEXCOORD6;
};

float lightAmount(float3 position, float3 normal)
{
    float3 diffuse, specular;
    calcLight(uniforms.lighting, uniforms.cameraPosition.xyz, position, normal,
        uniforms.specular.x, uniforms.specular.y, diffuse, specular);
    return colorAmount(diffuse + specular);
}

float lightDifferential(float3 oldPosition, float3 rayAdjustment,
    float oldLightAmount, float3 oldNormal)
{
    const float curvatureRadius = 2.0;
    float3 curveCenter = oldPosition - oldNormal * curvatureRadius;
    float3 oldRayDirection = normalize(oldPosition - uniforms.cameraPosition.xyz);
    float3 newRayDirection = oldRayDirection + rayAdjustment;
    float a = dot(newRayDirection, newRayDirection);
    float b = 2.0 * dot(newRayDirection, uniforms.cameraPosition.xyz - curveCenter);
    float c = dot(uniforms.cameraPosition.xyz - curveCenter,
        uniforms.cameraPosition.xyz - curveCenter) - curvatureRadius * curvatureRadius;
    float discriminant = b * b - 4.0 * a * c;
    if (discriminant < 0.0 || a < 1e-8) return 0.0;
    float distance = (-b - sqrt(discriminant)) / (2.0 * a);
    float3 newPosition = uniforms.cameraPosition.xyz + newRayDirection * distance;
    float3 newNormal = normalize(newPosition - curveCenter);
    return lightAmount(newPosition, newNormal) - oldLightAmount;
}

float2 drawingGradient(float3 worldPosition, float3 worldNormal,
    float3 viewNormal, float currentLightAmount)
{
    float4 projectedNormal = normalize(mul(uniforms.projection, float4(viewNormal, 0.0)));
    float2 cameraGradient = -projectedNormal.xy;
    float cameraPart = length(cameraGradient);
    float2 lightGradient = float2(
        lightDifferential(worldPosition, uniforms.cameraRight.xyz * 0.01,
            currentLightAmount, worldNormal),
        lightDifferential(worldPosition, uniforms.cameraUp.xyz * 0.01,
            currentLightAmount, worldNormal));
    float lightPart = min(2.0 * length(lightGradient), (1.0 - cameraPart) * (1.0 - cameraPart));
    float2 cameraDirection = cameraPart > 1e-6 ? cameraGradient / cameraPart : float2(0.0);
    float lightLength = length(lightGradient);
    float2 lightDirection = lightLength > 1e-6 ? lightGradient / lightLength : float2(0.0);
    return cameraPart * cameraDirection + lightPart * lightDirection;
}

[shader("vertex")]
VertexOutput main(VertexInput input)
{
    float4 worldPosition = mul(uniforms.model, float4(input.position, 1.0));
    VertexOutput output;
    float4 clipPosition = mul(uniforms.projection, mul(uniforms.view, worldPosition));
    float3 viewPosition = mul(uniforms.view, worldPosition).xyz;
    output.depthUV = clipPosition.xy / clipPosition.w * 0.5 + 0.5;
    output.strokeViewZ = viewPosition.z;
    output.strokeOrientation = float2(1.0, 0.0);
    output.curveAmount = 0.0;
    if (uniforms.specular.z > 0.5 && input.strokeSize > 0.0)
    {
        float3 worldNormal = normalize(mul(uniforms.model, float4(input.normal, 0.0)).xyz);
        float3 viewNormal = normalize(mul(uniforms.view, float4(worldNormal, 0.0)).xyz);
        float3 diffuse, specular;
        calcLight(uniforms.lighting, uniforms.cameraPosition.xyz, worldPosition.xyz, worldNormal,
            uniforms.specular.x, uniforms.specular.y, diffuse, specular);
        float2 gradient = drawingGradient(worldPosition.xyz, worldNormal, viewNormal,
            colorAmount(diffuse + specular));
        float gradientLength = length(gradient);
        if (input.enableRotation > 0.5 && gradientLength > 1e-6)
            output.strokeOrientation = normalize(float2(-gradient.y, gradient.x));
        output.curveAmount = gradientLength * input.curveFactor;

        float2 corner = input.uv * 2.0 - 1.0;
        float halfSizePixels = input.strokeSize * uniforms.renderSettings.y /
            max(clipPosition.w, 1e-4) * 0.5;
        // Screen Y is inverted by the Vulkan projection; preserve front-facing winding.
        float2 pixelOffset = float2(corner.x, -corner.y) * halfSizePixels;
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
