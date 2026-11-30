#pragma once

namespace game
{
	namespace patches
	{
		namespace kinematics
		{
			constexpr size_t call_length = 5;

			namespace def
			{
				memory::patch::entry_t arms;
				memory::patch::entry_t legs;
				std::atomic<bool>      applied { false };
			}

			inline auto apply() -> bool
			{
				if (def::applied.load(std::memory_order_acquire))
					return true;

				const uint64_t arms_addr = game::offsets::ik::arms_call;
				const uint64_t legs_addr = game::offsets::ik::legs_call;

				if (!arms_addr || !legs_addr)
					return false;

				if (!memory::patch::capture(def::arms, arms_addr, call_length)) return false;
				if (!memory::patch::capture(def::legs, legs_addr, call_length)) return false;

				if (!memory::patch::nop(def::arms)) return false;
				if (!memory::patch::nop(def::legs))
				{
					memory::patch::restore(def::arms);
					return false;
				}

				def::applied.store(true, std::memory_order_release);
				return true;
			}

			inline auto restore() -> bool
			{
				if (!def::applied.load(std::memory_order_acquire))
					return true;

				bool ok = memory::patch::restore(def::arms);
				ok &= memory::patch::restore(def::legs);

				if (ok)
					def::applied.store(false, std::memory_order_release);

				return ok;
			}
		}
	}
}
