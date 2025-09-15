#pragma once
#include "include.h"
#include <immintrin.h>

namespace utils
{
	namespace
	{
		__forceinline uint64_t _random64() noexcept
		{
			uint64_t v = 0;
			(void)_rdrand64_step(&v);
			return v;
		}

		template <uint64_t Min, uint64_t Max>
		__forceinline constexpr uint64_t random_int() noexcept
		{
			static_assert(Min <= Max, "invalid range");
			constexpr uint64_t range = Max - Min + 1;

			if constexpr(range == 0)
			{
				return Min + _random64();
			}
			else
			{
				constexpr uint64_t bound = (ULLONG_MAX / range) * range;
				uint64_t r;
				do { r = _random64(); } while(r >= bound);
				return Min + (r % range);
			}
		}


		template <typename StrT>
		__forceinline StrT random_str(int len) noexcept
		{
			using CharT = typename StrT::value_type;
			StrT out;
			if(len <= 0) return out;
			out.reserve(static_cast<size_t>(len));

			constexpr auto make_charset = []() constexpr {
					if constexpr(std::is_same_v<CharT, char>)
					{
						return std::array{
							'0','1','2','3','4','5','6','7','8','9',
							'A','B','C','D','E','F','G','H','I','J','K','L','M','N','O','P','Q','R','S','T','U','V','W','X','Y','Z',
							'a','b','c','d','e','f','g','h','i','j','k','l','m','n','o','p','q','r','s','t','u','v','w','x','y','z'
						};
					}
					else if constexpr(std::is_same_v<CharT, wchar_t>)
					{
						return std::array{
							L'0',L'1',L'2',L'3',L'4',L'5',L'6',L'7',L'8',L'9',
							L'A',L'B',L'C',L'D',L'E',L'F',L'G',L'H',L'I',L'J',L'K',L'L',L'M',L'N',L'O',L'P',L'Q',L'R',L'S',L'T',L'U',L'V',L'W',L'X',L'Y',L'Z',
							L'a',L'b',L'c',L'd',L'e',L'f',L'g',L'h',L'i',L'j',L'k',L'l',L'm',L'n',L'o',L'p',L'q',L'r',L's',L't',L'u',L'v',L'w',L'x',L'y',L'z'
						};
					}
					else static_assert(sizeof(CharT) == 0, "unsupported type");
				};

			static constexpr auto charset = make_charset();
			constexpr size_t N = charset.size();

			for(int i = 0; i < len; ++i) out.push_back(charset[random_int<0, N - 1>()]);
			return out;
		}
	}

	constexpr bool is_img(std::string_view str)
	{
		constexpr std::array<std::string_view, 17> exts = {
			".jpg", ".jpeg", ".png", ".gif", ".bmp", ".tiff", ".tif",
			".webp", ".svg", ".ico", ".raw", ".cr2", ".nef", ".arw",
			".heic", ".heif", ".avif"
		};

		size_t dot_pos = str.rfind('.');
		if(dot_pos == std::string_view::npos || dot_pos == str.length() - 1)
			return false;

		auto func1 = [](std::string_view a, std::string_view b) {
				if(a.length() != b.length()) return false;
				for(size_t i = 0; i < a.length(); ++i)
					if(std::tolower(static_cast<unsigned char>(a[i]))
					   != std::tolower(static_cast<unsigned char>(b[i])))
						return false;
				return true;
			};

		for(auto s : exts) if(func1(s, str.substr(dot_pos))) return true;
		return false;
	}

	constexpr std::string format_size(size_t bytes_size)
	{
		if(bytes_size == 0) return "0 B";

		constexpr std::array<const char*, 3> units = { "B", "KB", "MB" };
		constexpr std::array<double, 3> divisors = { 1.0, 1024.0, 1048576.0 };

		int unit_index = 2;

		while(unit_index > 0 && static_cast<double>(bytes_size) < divisors[unit_index])
			--unit_index;

		double size_in_unit = static_cast<double>(bytes_size) / divisors[unit_index];

		char buffer[32]{};
		std::to_chars_result result;

		if(unit_index == 0)
		{
			result = std::to_chars(buffer, buffer + sizeof(buffer), bytes_size);
		}
		else if(size_in_unit < 10.0)
		{
			result = std::to_chars(buffer, buffer + sizeof(buffer), size_in_unit, std::chars_format::fixed, 2);
		}
		else if(size_in_unit < 100.0)
		{
			result = std::to_chars(buffer, buffer + sizeof(buffer), size_in_unit, std::chars_format::fixed, 1);
		}
		else
		{
			result = std::to_chars(buffer, buffer + sizeof(buffer), static_cast<size_t>(std::round(size_in_unit)));
		}

		if(result.ec != std::errc{})
		{
			return "0 B";
		}

		std::string rstr(buffer, result.ptr);

		if(unit_index > 0)
		{
			if(rstr.find(".00") != std::string::npos)
			{
				rstr = rstr.substr(0, rstr.find(".00"));
			}
			else if(rstr.size() >= 3 &&
					rstr.substr(rstr.size() - 2) == "0" &&
					rstr.find('.') != std::string::npos)
			{
				rstr.pop_back();
				if(rstr.back() == '.')
				{
					rstr.pop_back();
				}
			}
		}

		rstr += " ";
		rstr += units[unit_index];
		return rstr;
	}
}