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
        assert(d && "Resource used after being destroyed");
        return *d;
    }
}