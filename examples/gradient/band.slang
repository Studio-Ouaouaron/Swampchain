#include "gradient.h"

[[vk::push_constant]] GradientPush push;

[shader("compute")]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    float2 uv = (float2(id.xy) + 0.5) / float2(push.image.size());
    if (all(abs(uv - 0.5) < float2(0.25, 0.25)))
        push.image[id.xy] = float4(0.1, 0.3, 1.0, 1.0);
}