#pragma once

#include <cassert>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

#include "core/error.hpp"

namespace fc {

// Accessors assert in Debug; calling value() on a failed Result (or error() on a successful one) is undefined in Release.
template <typename T>
class [[nodiscard]] Result {
public:
    Result(const T& value) : data_(std::in_place_index<0>, value) {}
    Result(T&& value) : data_(std::in_place_index<0>, std::move(value)) {}
    Result(Error error) : data_(std::in_place_index<1>, std::move(error)) {}

    bool ok() const noexcept { return data_.index() == 0; }

    T& value() &
    {
        assert(ok());
        return *std::get_if<0>(&data_);
    }

    const T& value() const&
    {
        assert(ok());
        return *std::get_if<0>(&data_);
    }

    T&& value() &&
    {
        assert(ok());
        return std::move(*std::get_if<0>(&data_));
    }

    const Error& error() const
    {
        assert(!ok());
        return *std::get_if<1>(&data_);
    }

private:
    std::variant<T, Error> data_;
};

template <>
class [[nodiscard]] Result<void> {
public:
    Result() = default;
    Result(Error error) : data_(std::in_place_index<1>, std::move(error)) {}

    bool ok() const noexcept { return data_.index() == 0; }

    void value() const { assert(ok()); }

    const Error& error() const
    {
        assert(!ok());
        return *std::get_if<1>(&data_);
    }

private:
    std::variant<std::monostate, Error> data_;
};

template <typename T>
Result<std::remove_cvref_t<T>> Ok(T&& value)
{
    return Result<std::remove_cvref_t<T>>(std::forward<T>(value));
}

inline Result<void> Ok()
{
    return Result<void>();
}

// Returns Error, which converts implicitly to any Result<T>.
inline Error Fail(ErrorCode code, std::wstring message, unsigned long win32 = 0)
{
    return Error{code, std::move(message), win32};
}

} // namespace fc
