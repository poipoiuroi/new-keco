#pragma once
#include "include.h"

struct net
{
    std::vector<std::string> _headers;
    std::vector<std::string> _cookies;
    std::string _user_agent;
    std::string _proxy;
    long _timeout{ 30 };
    long _attempts{ 5 };
    bool _follow_redirects{ true };
    bool _logs{ true };

    bool get_buffer(const std::string& url, std::vector<uint8_t>& buffer) noexcept;
    bool get_file(const std::string& url, const std::string& file_path) noexcept;
    size_t get_size(const std::string& url) noexcept;

private:
    bool perform_request(const std::string& url, std::vector<uint8_t>* buffer, const std::string* file_path) noexcept;
};