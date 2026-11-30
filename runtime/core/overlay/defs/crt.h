#pragma once

namespace overlay
{
	namespace crt
	{
		auto sprintf(char* buffer, const char* format, ...) -> int
		{
			va_list va;

			va_start(va, format);
			const int result = my_vsnprintf(_out_buffer, buffer, (size_t)-1, format, va);
			va_end(va);

			return result;
		}

		auto strlen(const char* str) -> int
		{
			int siz = 0; while (str && *str++ != '\0') siz++; return siz;
		}

		auto memcmp(const void* s1, const void* s2, int len) -> int
		{
			unsigned char* p = (unsigned char*)s1;
			unsigned char* q = (unsigned char*)s2;

			int status = 0;

			if (s1 == s2)
				return status;

			while (len > 0)
			{
				if (*p != *q)
				{
					status = (*p > *q) ? 1 : -1;
					break;
				}

				len--;
				p++;
				q++;
			}

			return status;
		}

		auto strstr(const char* s1, const char* s2) -> const char*
		{
			const auto length = overlay::crt::strlen(s2);

			if (!length) return s1;

			while (overlay::crt::strlen(s1) >= length)
			{
				if (overlay::crt::memcmp(s1, s2, length) == 0) return s1;

				s1++;
			}

			return (NULL);
		}

		auto wcscmp(const wchar_t* s1, const wchar_t* s2) -> int
		{
			while (*s1 == *s2++)
				if (*s1++ == 0)
					return (0);

			return (*(const unsigned int*)s1 - *(const unsigned int*)--s2);
		}

		auto wcslen(const wchar_t* str) -> int
		{
			int counter = 0;

			if (!str) return 0;

			for (; *str != '\0'; ++str)
				++counter;

			return counter;
		}
	}
}
