#pragma once
#include <cstdio>
#include <cstdlib>

#include "swampchain/Resource.h"
#include "device_impl.hpp"


namespace swamp {
    template <class Data>
    bool Resource<Data>::valid() const noexcept
    {
        return device_->pool<Data>().valid(handle_);
    }

    template <class Data>
    Data& Resource<Data>::data() const
    {
        Data* d = device_->pool<Data>().get(handle_);
        if (!d)
        {
            std::fputs("swampchain: resource used after being destroyed\n", stderr);
            std::abort();
        }
        return *d;
    }
}