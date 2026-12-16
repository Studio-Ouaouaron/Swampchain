#include "voxels.h"

[[vk::push_constant]] VoxelPush push;

struct Ray { float3 origin, direction; };
struct Hit { bool found; float3 color; };

/// A cube of cells that a ray can walk through. Positions are in voxels.
interface IGrid
{
    static int   size();      ///< Cells per side.
    static float cell_size(); ///< Voxels per side of a cell.

    /// Called for each cell on the way. Returns a hit to stop there.
    Hit visit(int3 cell, Ray ray);
}

/// Visits the cells along the ray, from the nearest, until one returns a hit.
Hit walk<G : IGrid>(G grid, Ray ray)
{
    const float3 inverse = 1.0 / ray.direction;
    const int3   step    = int3(sign(ray.direction));

    // Where the ray enters and leaves the cube.
    const float3 a = -ray.origin * inverse;
    const float3 b = (G.size() * G.cell_size() - ray.origin) * inverse;
    const float3 near = min(a, b), far = max(a, b);
    const float  enter = max(max(near.x, near.y), max(near.z, 0));
    const float  leave = min(min(far.x, far.y), far.z);
    if (enter >= leave) return {};

    int3   cell = clamp(int3(floor((ray.origin + ray.direction * enter) / G.cell_size())), 0, G.size() - 1);
    float3 next = ((cell + max(step, 0)) * G.cell_size() - ray.origin) * inverse; // distance to the next cell, on each axis

    while (all(cell >= 0) && all(cell < G.size()))
    {
        const Hit hit = grid.visit(cell, ray);
        if (hit.found) return hit;

        // Step into the nearest neighbour.
        const int axis = next.x < next.y ? (next.x < next.z ? 0 : 2) : (next.y < next.z ? 1 : 2);
        cell[axis] += step[axis];
        next[axis] += abs(inverse[axis]) * G.cell_size();
    }
    return {};
}

/// The voxels inside one brick.
struct Brick : IGrid
{
    uint first_voxel;

    static int   size()      { return BRICK_SIZE; }
    static float cell_size() { return 1; }

    Hit visit(int3 cell, Ray ray)
    {
        const uint color = push.voxels[first_voxel + cell.x + BRICK_SIZE * (cell.y + BRICK_SIZE * cell.z)];
        if (color == 0) return {};
        return { true, float3(color & 255, (color >> 8) & 255, (color >> 16) & 255) / 255.0 };
    }
}

/// The whole world, made of bricks.
struct World : IGrid
{
    static int   size()      { return WORLD_SIZE; }
    static float cell_size() { return BRICK_SIZE; }

    Hit visit(int3 cell, Ray ray)
    {
        const uint number = push.brick_map[cell.x + WORLD_SIZE * (cell.y + WORLD_SIZE * cell.z)];
        if (number == 0) return {}; // empty: skips 4 voxels at once

        const Brick brick = { (number - 1) * BRICK_SIZE * BRICK_SIZE * BRICK_SIZE };
        ray.origin -= cell * BRICK_SIZE; // relative to the brick
        return walk(brick, ray);
    }
}

[shader("compute")]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float2 size = push.image.size();
    if (any(id.xy >= uint2(size))) return;

    // A camera turning around the center.
    const float3 center  = WORLD_SIZE * BRICK_SIZE / 2.0;
    const float3 eye     = center + float3(cos(push.angle), 0.5, sin(push.angle)) * 160;
    const float3 forward = normalize(center - eye);
    const float3 right   = normalize(cross(forward, float3(0, 1, 0)));
    const float3 up      = cross(right, forward);
    const float2 screen  = (id.xy + 0.5 - size / 2) / size.y;

    const Ray   ray = { eye, normalize(forward * 1.2 + right * screen.x - up * screen.y) };
    const World world = {};
    const Hit   hit = walk(world, ray);

    const float3 background = float3(0.05, 0.06, 0.1);
    push.image[id.xy] = float4(hit.found ? hit.color : background, 1);
}