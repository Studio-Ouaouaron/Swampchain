#pragma once

#ifdef SWAMP_DEBUG // the id of this shader
    struct SwampError { uint found, index, count, is_write; };
    [[vk::binding(1, 0)]] RWStructuredBuffer<SwampError> swamp_errors;

    /// Remembers the first mistake of this shader.
    void swamp_report(uint index, uint count, uint is_write)
    {
        uint already_found;
        InterlockedExchange(swamp_errors[SWAMP_DEBUG].found, 1, already_found);
        if (already_found != 0) return;
        swamp_errors[SWAMP_DEBUG].index    = index;
        swamp_errors[SWAMP_DEBUG].count    = count;
        swamp_errors[SWAMP_DEBUG].is_write = is_write;
    }
#endif


namespace swamp
{
    #ifdef SWAMP_DEBUG
    T load_checked<T>(T* data, uint count, uint i)
    {
        if (i < count) return data[i];
        swamp_report(i, count, 0);
        return __default<T>();
    }
    void store_checked<T>(T* data, uint count, uint i, T value)
    {
        if (i < count) data[i] = value;
        else swamp_report(i, count, 1);
    }
    #endif

    public typealias Ptr<T> = T*;

    public struct Span<T>
    {
        public T*   data;
        public uint count;

        public __subscript(uint i) -> T
        {
        #ifdef SWAMP_DEBUG
            get { return load_checked(data, count, i); }
            [nonmutating] set { store_checked(data, count, i, newValue); }
        #else
            get { return data[i]; }
            [nonmutating] set { data[i] = newValue; }
        #endif
        }
    }
}