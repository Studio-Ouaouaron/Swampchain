#pragma once
#include "swampchain/swampchain.h"

#define BRICK_SIZE 4   // voxels per side of a brick
#define WORLD_SIZE 32  // bricks per side of the world: 32 * 4 = 128 voxels

struct VoxelPush
{
    swamp::Image2D<float> image;
    float                 angle;
    swamp::Span<uint32_t> brick_map; ///< For each cell of the world: 0 if empty, otherwise brick number + 1.
    swamp::Span<uint32_t> voxels;    ///< 64 colors per brick, one after another. 0 is empty.
};