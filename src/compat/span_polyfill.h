#pragma once
// Minimal std::span polyfill for ESP32 toolchain without C++20 <span>
#include <cstddef>
#include <cstdint>

namespace std {

inline constexpr std::size_t dynamic_extent = static_cast<std::size_t>(-1);

template <typename T, std::size_t Extent = dynamic_extent>
class span {
public:
    constexpr span() noexcept : ptr_(nullptr), size_(0) {}
    constexpr span(T* ptr, std::size_t count) noexcept : ptr_(ptr), size_(count) {}

    constexpr T* data() const noexcept { return ptr_; }
    constexpr std::size_t size() const noexcept { return size_; }
    constexpr bool empty() const noexcept { return size_ == 0; }

    constexpr T& operator[](std::size_t i) const { return ptr_[i]; }

private:
    T* ptr_;
    std::size_t size_;
};

}  // namespace std
