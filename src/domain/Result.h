#pragma once

#include <string>
#include <utility>

namespace domain {

template <typename T>
class Result {
public:
    static Result ok(T value) { return Result(std::move(value), {}, true); }
    static Result fail(std::string reason) { return Result({}, std::move(reason), false); }

    bool isOk() const { return m_ok; }
    explicit operator bool() const { return m_ok; }

    const T& value() const { return m_value; }
    T& value() { return m_value; }
    const std::string& error() const { return m_error; }

private:
    Result(T value, std::string error, bool ok)
        : m_value(std::move(value)), m_error(std::move(error)), m_ok(ok) {}

    T m_value{};
    std::string m_error;
    bool m_ok = false;
};

class Status {
public:
    static Status ok() { return Status({}, true); }
    static Status fail(std::string reason) { return Status(std::move(reason), false); }

    bool isOk() const { return m_ok; }
    explicit operator bool() const { return m_ok; }
    const std::string& error() const { return m_error; }

private:
    Status(std::string error, bool ok) : m_error(std::move(error)), m_ok(ok) {}

    std::string m_error;
    bool m_ok = false;
};

}
