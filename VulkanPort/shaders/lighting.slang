static const int directionalLightCount = 9;

struct DirectionalLight
{
    float4 directionToLight;
    float4 weightedColor;
};

struct SceneLighting
{
    float4 ambient;
    DirectionalLight directional[directionalLightCount];
};

float colorAmount(float3 color)
{
    return color.r + color.g + color.b;
}

void calcLight(SceneLighting lights, float3 cameraPosition, float3 worldPosition,
    float3 worldNormal, float specularIntensity, float specularPower,
    out float3 diffuseTotal, out float3 specularTotal)
{
    float3 dirToCamera = normalize(cameraPosition - worldPosition);
    diffuseTotal = lights.ambient.xyz;
    specularTotal = float3(0.0);

    for (int i = 0; i < directionalLightCount; ++i)
    {
        float3 lightColor = lights.directional[i].weightedColor.xyz;
        float3 dirToLight = lights.directional[i].directionToLight.xyz;
        float3 phongDiffuse = lightColor * max(0.0, dot(dirToLight, worldNormal));
        diffuseTotal += phongDiffuse;

        float3 reflectedDir = normalize(reflect(-dirToLight, worldNormal));
        float phongSpecular = pow(max(0.0, dot(reflectedDir, dirToCamera)), specularPower);
        specularTotal += lightColor * phongSpecular;
    }
    specularTotal *= specularIntensity;
}

float calcLightAmount(SceneLighting lights, float3 cameraPosition, float3 worldPosition,
    float3 worldNormal, float specularIntensity, float specularPower)
{
    float3 diffuseTotal, specularTotal;
    calcLight(lights, cameraPosition, worldPosition, worldNormal, specularIntensity,
        specularPower, diffuseTotal, specularTotal);
    return colorAmount(diffuseTotal + specularTotal);
}

float3 litStrokeColor(float3 baseColor, float3 diffuseTotal, float3 specularTotal)
{
    return baseColor * (diffuseTotal + specularTotal);
}
