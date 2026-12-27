struct FragmentInput
{
    [[vk::location(0)]] float3 viewPosition : TEXCOORD0;
};

[shader("fragment")]
float4 main(FragmentInput input) : SV_Target0
{
    return float4(input.viewPosition, 1.0);
}
