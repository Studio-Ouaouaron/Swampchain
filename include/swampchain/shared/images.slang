#pragma once


[[vk::binding(0, 0)]] RWTexture2D<float4> swamp_images[];
[[vk::binding(0, 0)]] RWTexture2D<uint4>  swamp_images_uint[];
[[vk::binding(0, 0)]] RWTexture3D<float4> swamp_images_3d[];
[[vk::binding(0, 0)]] RWTexture3D<uint4>  swamp_images_3d_uint[];


interface ITexelType
{
    associatedtype Texel;
    static Texel load(uint index, uint2 p);
    static Texel load(uint index, uint3 p);
    static void store(uint index, uint2 p, Texel value);
    static void store(uint index, uint3 p, Texel value);
    static uint2 size_2d(uint index);
    static uint3 size_3d(uint index);
}

extension float : ITexelType
{
    typealias Texel = float4;
    static float4 load(uint index, uint2 p) { return swamp_images[NonUniformResourceIndex(index)][p]; }
    static float4 load(uint index, uint3 p) { return swamp_images_3d[NonUniformResourceIndex(index)][p]; }
    static void store(uint index, uint2 p, float4 value) { swamp_images[NonUniformResourceIndex(index)][p] = value; }
    static void store(uint index, uint3 p, float4 value) { swamp_images_3d[NonUniformResourceIndex(index)][p] = value; }
    static uint2 size_2d(uint index) { uint2 s; swamp_images[NonUniformResourceIndex(index)].GetDimensions(s.x, s.y); return s; }
    static uint3 size_3d(uint index) { uint3 s; swamp_images_3d[NonUniformResourceIndex(index)].GetDimensions(s.x, s.y, s.z); return s; }
}

extension uint : ITexelType
{
    typealias Texel = uint4;
    static uint4 load(uint index, uint2 p) { return swamp_images_uint[NonUniformResourceIndex(index)][p]; }
    static uint4 load(uint index, uint3 p) { return swamp_images_3d_uint[NonUniformResourceIndex(index)][p]; }
    static void store(uint index, uint2 p, uint4 value) { swamp_images_uint[NonUniformResourceIndex(index)][p] = value; }
    static void store(uint index, uint3 p, uint4 value) { swamp_images_3d_uint[NonUniformResourceIndex(index)][p] = value; }
    static uint2 size_2d(uint index) { uint2 s; swamp_images_uint[NonUniformResourceIndex(index)].GetDimensions(s.x, s.y); return s; }
    static uint3 size_3d(uint index) { uint3 s; swamp_images_3d_uint[NonUniformResourceIndex(index)].GetDimensions(s.x, s.y, s.z); return s; }
}

namespace swamp
{
    struct Image2D<T : ITexelType>
    {
        uint index;
        uint2 size() { return T.size_2d(index); }
        /// equivalent of [] operator
        __subscript(uint2 p) -> T.Texel
        {
            get { return T.load(index, p); }
            [nonmutating] set { T.store(index, p, newValue); }
        }
    }

    struct Image3D<T : ITexelType>
    {
        uint index;
        uint3 size() { return T.size_3d(index); }
        __subscript(uint3 p) -> T.Texel
        {
            get { return T.load(index, p); }
            [nonmutating] set { T.store(index, p, newValue); }
        }
    }
}