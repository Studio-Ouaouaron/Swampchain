#include "double.h"

[[vk::push_constant]] DoublePush push;

[shader("compute")]
[numthreads(64, 1, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    /// With the check missing would print an error with the message handler if validation is enabled and not allow modification.
    if (id.x >= push.values.count) return;
    push.values[id.x] *= 2;
}