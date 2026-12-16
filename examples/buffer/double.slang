#include "double.h"

[[vk::push_constant]] DoublePush push;

[shader("compute")]
[numthreads(64, 1, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.values.count) return;
    push.values[id.x] *= 2;
}