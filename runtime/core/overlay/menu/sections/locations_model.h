#pragma once

#include <string>
#include <vector>

namespace sections
{
	namespace locations
	{
		struct saved_t
		{
			std::string name;
			float       x, y, z;
			bool        favorite;
		};

		namespace def
		{
			inline std::vector<saved_t> saved;
			inline bool                 saved_loaded = false;
		}
	}
}
