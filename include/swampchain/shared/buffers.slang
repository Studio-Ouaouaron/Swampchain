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
    public typealias Ptr<T> = T*;

    public struct Span<T>
    {
        public T*   data;
        public uint count;

        public __subscript(uint i) -> T
        {
            get
            {
            #ifdef SWAMP_DEBUG
                if (i >= count) { swamp_report(i, count, 0); return __default<T>(); }
            #endif
                return data[i];
            }
            [nonmutating] set
            {
            #ifdef SWAMP_DEBUG
                if (i >= count) { swamp_report(i, count, 1); return; }
            #endif
                data[i] = newValue;
            }
        }
    }
}