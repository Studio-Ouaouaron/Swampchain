#include "gradient.h"

[[vk::push_constant]] GradientPush push;

[shader("compute")]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    RWTexture2D<float4> image = swamp_images[push.image];
    uint2 size;
    image.GetDimensions(size.x, size.y);

    float2 uv = (float2(id.xy) + 0.5) / float2(size);
    if (all(abs(uv - 0.5) < float2(0.25, 0.25)))
        image[id.xy] = float4(.1, 0.3, 1.0, 1.0);
}