#pragma once
#include <vector>

/// Documentation
template <typename T> class Box final
{
public:
    constexpr explicit Box(T value) noexcept : m_value{value} {}
    [[nodiscard]] auto Get() const -> const T&
    {
        return m_value;
    }

private:
    T m_value{};
};

const auto raw = R"(a "raw" string)";
std::vector<std::string> names{"a", L"b"};
int number = 0xFF'00 + 1'000;
