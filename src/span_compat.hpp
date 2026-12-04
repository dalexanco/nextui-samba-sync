#ifndef __SPAN_COMPAT_HPP__
#define __SPAN_COMPAT_HPP__

#include <array>
#include <cstddef>
#include <vector>

// The read-only part of std::span (C++20) that the UI framework uses. The
// pak builds as C++17, because the device toolchain is gcc 8.3; the framework
// came from nextui-music-player, which builds as C++23.

namespace compat {

template <class T>
class span {
public:
    constexpr span() = default;
    constexpr span(T* data, std::size_t size) : first(data), count(size) {}
    template <std::size_t N>
    constexpr span(T (&array)[N]) : first(array), count(N) {}
    template <class U, std::size_t N>
    constexpr span(const std::array<U, N>& array) : first(array.data()), count(N) {}
    template <class U>
    span(const std::vector<U>& vector) : first(vector.data()), count(vector.size()) {}

    constexpr T* begin() const { return first; }
    constexpr T* end() const { return first + count; }
    constexpr T* data() const { return first; }
    constexpr std::size_t size() const { return count; }
    constexpr bool empty() const { return count == 0; }
    constexpr T& operator[](std::size_t index) const { return first[index]; }

private:
    T* first          = nullptr;
    std::size_t count = 0;
};

}  // namespace compat

#endif
