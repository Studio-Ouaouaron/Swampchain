struct VertexOut
{
    float4 position : SV_Position;
    float3 color;
};

static const float2 kPositions[3] = { float2(0, -0.6), float2(-0.6, 0.6), float2(0.6, 0.6) };
static const float3 kColors[3]    = { float3(1, 0, 0), float3(0, 1, 0), float3(0, 0, 1) };

[shader("vertex")]
VertexOut vertex_main(uint vertex : SV_VertexID)
{
    VertexOut output;
    output.position = float4(kPositions[vertex], 0, 1);
    output.color    = kColors[vertex];
    return output;
}

[shader("fragment")]
float4 fragment_main(VertexOut input) : SV_Target
{
    return float4(input.color, 1);
}