#pragma once
#include <utility> 


template<typename T1, typename T2>
struct Pair {
    T1 first;
    T2 second;

    // constexpr для создания на этапе компиляции, чтобы соответсвовать std::pair
    constexpr Pair() = default;
    constexpr Pair(const T1& a, const T2& b) : first(a), second(b) {}
    constexpr Pair(T1&& a, T2&& b) : first(std::forward<T1>(a)), second(std::forward<T2>(b)) {}

    Pair(const Pair&) = default;
    Pair(Pair&&) = default;
    Pair& operator=(const Pair&) = default;
    Pair& operator=(Pair&&) = default;
};