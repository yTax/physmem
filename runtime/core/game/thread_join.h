#pragma once

#include <windows.h>

#include <algorithm>
#include <mutex>
#include <vector>

namespace game::threads
{
	// Joins a worker-handle set with a hard budget. Handles are closed only
	// after the owning thread actually exited; still-running handles are put
	// back so a later call can join them. Returns false while any worker can
	// still execute inside the mapped image.
	inline bool join_handles(std::vector<HANDLE>& handles, std::mutex& mtx,
	                         DWORD budget_ms)
	{
		std::vector<HANDLE> local;
		{
			std::lock_guard<std::mutex> lock(mtx);
			local.swap(handles);
		}
		if (local.empty()) return true;

		for (size_t i = 0; i < local.size(); i += MAXIMUM_WAIT_OBJECTS)
		{
			const DWORD count = (DWORD)((std::min)(local.size() - i,
				(size_t)MAXIMUM_WAIT_OBJECTS));
			WaitForMultipleObjects(count, local.data() + i, TRUE, budget_ms);
		}

		bool joined = true;
		std::vector<HANDLE> alive;
		alive.reserve(local.size());
		for (HANDLE h : local)
		{
			if (WaitForSingleObject(h, 0) == WAIT_OBJECT_0)
				CloseHandle(h);
			else
			{
				alive.push_back(h);
				joined = false;
			}
		}
		if (!alive.empty())
		{
			std::lock_guard<std::mutex> lock(mtx);
			handles.insert(handles.end(), alive.begin(), alive.end());
		}
		return joined;
	}
}
