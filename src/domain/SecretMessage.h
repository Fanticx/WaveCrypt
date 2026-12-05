#pragma once

#include <string>

namespace domain {

class SecretMessage {
public:
    SecretMessage() = default;
    SecretMessage(std::string text, std::string password)
        : m_text(std::move(text)), m_password(std::move(password)) {}

    const std::string& text() const { return m_text; }
    const std::string& password() const { return m_password; }

    bool isValid() const { return !m_text.empty() && !m_password.empty(); }

    size_t byteLength() const { return m_text.size(); }

private:
    std::string m_text;
    std::string m_password;
};

}
