#pragma once
#include <type_traits>



namespace swamp
{
    template <class T>
    concept ErrorCode = std::is_enum_v<T> && requires { T::UNKNOWN; };

    template <ErrorCode T>
    class Error {
    public:
        using Code = T;

        constexpr explicit Error(T code = T::UNKNOWN) noexcept : code_(code) {}
        [[nodiscard]] constexpr T code() const noexcept { return code_; }

    private:
        T code_;
    };
}