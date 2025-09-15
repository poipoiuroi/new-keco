#include "include.h"

#include <curl/curl/curl.h>

namespace
{
    static size_t write_to_vector(void* ptr, size_t size, size_t nmemb, void* userdata)
    {
        const size_t bytes = size * nmemb;
        auto* buf = static_cast<std::vector<uint8_t>*>(userdata);
        const auto* begin = static_cast<const uint8_t*>(ptr);
        buf->insert(buf->end(), begin, begin + bytes);
        return bytes;
    }

    static size_t write_to_file(void* ptr, size_t size, size_t nmemb, void* userdata)
    {
        const size_t bytes = size * nmemb;
        auto* ofs = static_cast<std::ofstream*>(userdata);
        ofs->write(static_cast<const char*>(ptr), static_cast<std::streamsize>(bytes));
        return bytes;
    }

    static std::string make_cookie_header(const std::vector<std::string>& cookies)
    {
        if(cookies.empty()) return {};
        size_t total_len = 0;
        for(const auto& c : cookies) total_len += c.size();
        total_len += std::max<size_t>(0, static_cast<int>(cookies.size()) - 1) * 2;

        std::string out;
        out.reserve(total_len);
        for(size_t i = 0; i < cookies.size(); ++i)
        {
            if(i) out += "; ";
            out += cookies[i];
        }
        return out;
    }
}

bool net::get_buffer(const std::string& url, std::vector<uint8_t>& buffer) noexcept
{
    return perform_request(url, &buffer, nullptr);
}

bool net::get_file(const std::string& url, const std::string& file_path) noexcept
{
    return perform_request(url, nullptr, &file_path);
}

size_t net::get_size(const std::string& url) noexcept
{
    CURL* raw = curl_easy_init();
    if(!raw) return 0ull;
    std::unique_ptr<CURL, void(*)(CURL*)> curl(raw, [](CURL* c) { curl_easy_cleanup(c); });

    struct curl_slist* hdr = nullptr;
    for(const auto& h : _headers) hdr = curl_slist_append(hdr, h.c_str());
    std::unique_ptr<curl_slist, void(*)(curl_slist*)> hdr_guard(hdr, [](curl_slist* s) { if(s) curl_slist_free_all(s); });

    curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl.get(), CURLOPT_NOBODY, 1L);
    curl_easy_setopt(curl.get(), CURLOPT_HEADER, 0L);
    curl_easy_setopt(curl.get(), CURLOPT_FOLLOWLOCATION, static_cast<long>(_follow_redirects));
    curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT, _timeout);
    curl_easy_setopt(curl.get(), CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl.get(), CURLOPT_SSL_VERIFYHOST, 0L);
    curl_easy_setopt(curl.get(), CURLOPT_NOSIGNAL, 1L);

    if(!_user_agent.empty()) curl_easy_setopt(curl.get(), CURLOPT_USERAGENT, _user_agent.c_str());
    if(!_proxy.empty()) curl_easy_setopt(curl.get(), CURLOPT_PROXY, _proxy.c_str());

    if(!_cookies.empty())
    {
        const std::string cookies = make_cookie_header(_cookies);
        curl_easy_setopt(curl.get(), CURLOPT_COOKIE, cookies.c_str());
    }

    const CURLcode res = curl_easy_perform(curl.get());

    curl_off_t cl = -1;
    if(res == CURLE_OK)
    {
        curl_easy_getinfo(curl.get(), CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &cl);
    }
    else if(_logs)
    {
        std::printf("cURL error (size): %s\n", curl_easy_strerror(res));
    }

    return (cl >= 0) ? static_cast<size_t>(cl) : 0ull;
}

bool net::perform_request(const std::string& url, std::vector<uint8_t>* buffer, const std::string* file_path) noexcept
{
    CURL* raw = curl_easy_init();
    if(!raw) return false;
    std::unique_ptr<CURL, void(*)(CURL*)> curl(raw, [](CURL* c) { curl_easy_cleanup(c); });

    struct curl_slist* hdr = nullptr;
    for(const auto& h : _headers) hdr = curl_slist_append(hdr, h.c_str());
    std::unique_ptr<curl_slist, void(*)(curl_slist*)> hdr_guard(hdr, [](curl_slist* s) { if(s) curl_slist_free_all(s); });

    const std::string cookie_str = make_cookie_header(_cookies);

    std::ofstream ofs;
    std::string part_path;
    curl_off_t resume_from = 0;

    if(file_path)
    {
        part_path = *file_path + ".part";
        if(std::filesystem::exists(part_path))
        {
            resume_from = static_cast<curl_off_t>(std::filesystem::file_size(part_path));
        }
    }

    bool success = false;
    CURLcode res = CURLE_OK;

    for(long attempt = 0; attempt < _attempts && !success; ++attempt)
    {
        curl_easy_reset(curl.get());

        curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl.get(), CURLOPT_HTTPHEADER, hdr);
        curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT, _timeout);
        curl_easy_setopt(curl.get(), CURLOPT_FOLLOWLOCATION, static_cast<long>(_follow_redirects));
        curl_easy_setopt(curl.get(), CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl.get(), CURLOPT_SSL_VERIFYHOST, 0L);
        curl_easy_setopt(curl.get(), CURLOPT_ACCEPT_ENCODING, "");
        curl_easy_setopt(curl.get(), CURLOPT_NOSIGNAL, 1L);

        if(!_user_agent.empty()) curl_easy_setopt(curl.get(), CURLOPT_USERAGENT, _user_agent.c_str());
        if(!_proxy.empty()) curl_easy_setopt(curl.get(), CURLOPT_PROXY, _proxy.c_str());
        if(!cookie_str.empty()) curl_easy_setopt(curl.get(), CURLOPT_COOKIE, cookie_str.c_str());

        if(buffer)
        {
            buffer->clear();
            curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, write_to_vector);
            curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, buffer);
        }
        else if(file_path)
        {
            ofs.open(part_path, std::ios::binary | std::ios::app);
            if(!ofs.is_open())
            {
                if(_logs) std::printf("Failed to open file: %s\n", part_path.c_str());
                break;
            }
            curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, write_to_file);
            curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &ofs);

            if(resume_from > 0)
                curl_easy_setopt(curl.get(), CURLOPT_RESUME_FROM_LARGE, resume_from);
        }

        res = curl_easy_perform(curl.get());
        if(ofs.is_open()) ofs.close();

        if(res == CURLE_OK)
        {
            success = true;
            if(file_path)
            {
                std::error_code ec;
                std::filesystem::rename(part_path, *file_path, ec);
                if(ec && _logs)
                    std::printf("Failed to rename %s -> %s : %s\n", part_path.c_str(), file_path->c_str(), ec.message().c_str());
            }
        }
        else
        {
            if(file_path && std::filesystem::exists(part_path))
            {
                resume_from = static_cast<curl_off_t>(std::filesystem::file_size(part_path));
            }
            if(_logs)
            {
                std::printf("cURL error: %s\n", curl_easy_strerror(res));
                std::printf("Attempt %ld for URL: %s\n", attempt + 1, url.c_str());
            }
        }
    }

    return success;
}