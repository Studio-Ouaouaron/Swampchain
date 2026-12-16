#include "gradient.h"

[[vk::push_constant]] GradientPush push;

[shader("compute")]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    float2 uv = (float2(id.xy) + 0.5) / float2(push.image.size());
    push.image[id.xy] = float4(uv, 0.5 + 0.5 * sin(push.time), 1.0);
}