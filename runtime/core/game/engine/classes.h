#pragma once
#include "remote_ptr.h"

namespace game
{
	class c_ped;
	namespace vis { auto check(remote_ptr<c_ped> ped, int min_pixels) -> bool; }

	namespace helper
	{
		enum vehicle_engine_state
		{
			off = 0,
			started = 23,
			stoppes = 50
		};
	}

	inline auto is_valid_ptr(uint64_t p) -> bool
	{
		return p >= 0x10000ULL
		    && p <  0x00007FFFFFFFFFFFULL
		    && (p & 0x7ULL) == 0;
	}

	struct vec3 { float x, y, z; };

	struct matrix4x4
	{
		float _11, _12, _13, _14;
		float _21, _22, _23, _24;
		float _31, _32, _33, _34;
		float _41, _42, _43, _44;
	};

	class c_extension : public remote_object
	{
	public:
		auto vtable() -> uint64_t
		{
			return memory::read<uint64_t>(self);
		}

		auto get_extension_id_func() -> uint64_t
		{
			uint64_t vt = vtable();
			if (!vt) return 0;
			return memory::read<uint64_t>(vt + 0x18);
		}

		auto flags() -> uint32_t
		{
			return memory::read<uint32_t>(self + 0x8);
		}
	};

	class c_extension_list : public remote_object
	{
	public:

		auto find(uint64_t target_get_ext_id_func) -> remote_ptr<c_extension>
		{
			uint64_t head = memory::read<uint64_t>(self);

			for (int i = 0; i < 32 && head; i++)
			{
				uint64_t ext  = memory::read<uint64_t>(head);
				uint64_t next = memory::read<uint64_t>(head + 8);

				if (ext)
				{
					auto e = (remote_ptr<c_extension>)ext;
					if (e->get_extension_id_func() == target_get_ext_id_func)
						return e;
				}

				head = next;
			}

			return nullptr;
		}
	};

	class c_net_object : public remote_object
	{
	public:
		enum : uint16_t
		{
			NET_OBJ_TYPE_PLAYER = 0xB,
		};

		auto network_id() -> uint16_t
		{
			return memory::read<uint16_t>(self + 0xA);
		}

		auto object_type() -> uint16_t
		{
			return memory::read<uint16_t>(self + 0x8);
		}

		auto is_player() -> bool
		{
			return object_type() == NET_OBJ_TYPE_PLAYER;
		}
	};

	class c_custom_shader_effect_vehicle : public remote_object
	{
	public:
		auto license_plate() -> std::string
		{
			uint8_t raw[8] = {};
			if (import::call::nt_read_virtual_memory(memory::def::process_handle, (self + 0x150), raw, 8, nullptr) != 0)
				return std::string();

			char out[9] = {};
			int  n = 0;
			for (int i = 0; i < 8; i++)
			{
				uint8_t b = raw[i];
				if (b == 0) break;
				if (b >= 36)       out[n++] = ' ';
				else if (b >= 10)  out[n++] = (char)('A' + (b - 10));
				else               out[n++] = (char)('0' + b);
			}
			while (n > 0 && out[n - 1] == ' ') n--;
			out[n] = 0;
			return std::string(out);
		}
	};

	class c_draw_handler : public remote_object
	{
	public:
		auto shader_effect() -> remote_ptr<c_custom_shader_effect_vehicle>
		{
			uint64_t p = memory::read<uint64_t>(self + 0x20);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_custom_shader_effect_vehicle>)p;
		}

		auto occlusion_query_id() -> uint8_t
		{
			return memory::read<uint8_t>(self + 0x2B);
		}
	};

	class c_skeleton_data : public remote_object
	{
	public:
		auto bone_id_table() -> uint64_t
		{
			return memory::read<uint64_t>(self + 0x10);
		}

		auto bone_id_slots() -> uint16_t
		{
			return memory::read<uint16_t>(self + 0x18);
		}

		auto bone_count() -> uint16_t
		{
			return memory::read<uint16_t>(self + 0x1A);
		}
	};

	class c_skeleton : public remote_object
	{
	public:
		auto transform() -> matrix4x4
		{
			return memory::read<matrix4x4>(self + 0x8);
		}

		auto bones_address() -> uint64_t
		{
			return self + 0x18;
		}

		auto bone_matrix(uint32_t index) -> matrix4x4
		{
			return memory::read<matrix4x4>(bones_address() + (uint64_t)index * 0x40);
		}
	};

	class c_frag_type : public remote_object
	{
	public:
		auto skeleton() -> remote_ptr<c_skeleton>
		{
			uint64_t p = memory::read<uint64_t>(self + 0x178);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_skeleton>)p;
		}
	};

	class c_frag_inst : public remote_object
	{
	public:
		auto type() -> remote_ptr<c_frag_type>
		{
			uint64_t p = memory::read<uint64_t>(self + 0x68);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_frag_type>)p;
		}

		auto skeleton() -> remote_ptr<c_skeleton>
		{
			auto t = type();
			if (!t) return nullptr;
			return t->skeleton();
		}
	};

	class c_ped_personality : public remote_object
	{
	public:
		auto entry_address(uint16_t idx) -> uint64_t
		{
			return self + (uint64_t)idx * (uint64_t)game::offsets::personality::entry_size;
		}

		auto is_male(uint16_t idx) -> int
		{
			uint8_t v = memory::read<uint8_t>(entry_address(idx) + game::offsets::personality::is_male);
			if (v != 0 && v != 1) return -1;
			return v ? 1 : 0;
		}
	};

	class c_ped_model_info : public remote_object
	{
	public:
		auto personality_idx() -> int16_t
		{
			return memory::read<int16_t>(self + game::offsets::ped_mi::personality_idx);
		}
	};

	class c_player_info : public remote_object
	{
	public:
		auto player_id() -> int
		{
			return memory::read<int>(self + 0xE8);
		}

		auto peer_address() -> uint64_t
		{
			return self + 0x20;
		}

		auto set_stamina(float v) -> void
		{
			memory::write<float>(self + 0xD54, v);
		}

		auto max_stamina() -> float
		{
			return memory::read<float>(self + 0xD58);
		}

		auto run_speed_mult() -> float
		{
			return memory::read<float>(self + 0xD50);
		}

		auto set_run_speed_mult(float v) -> void
		{
			memory::write<float>(self + 0xD50, v);
		}
	};

	class c_weapon_info : public remote_object
	{
	public:
		auto name() -> std::string
		{
			uint64_t str_ptr = memory::read<uint64_t>(self + 0x5F0);
			if (!str_ptr) return std::string();
			return memory::read_string(str_ptr, 64);
		}
	};

	class c_cweapon_info : public remote_object
	{
	public:
		auto bullet_speed() -> float
		{
			return memory::read<float>(self + 0x11C);
		}

		auto weapon_range() -> float
		{
			return memory::read<float>(self + 0x28C);
		}

		auto weapon_hash() -> uint32_t
		{
			return memory::read<uint32_t>(self + 0x10);
		}

		auto ammo_type() -> int32_t
		{
			uint64_t p = memory::read<uint64_t>(self + 0x60);
			if (!is_valid_ptr(p)) return 0;
			return memory::read<int32_t>(p + 0x10);
		}
	};

	class c_cweapon : public remote_object
	{
	public:
		auto weapon_info() -> remote_ptr<c_cweapon_info>
		{
			uint64_t p = memory::read<uint64_t>(self + 0x40);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_cweapon_info>)p;
		}

	};

	class c_ped_equipped_weapon : public remote_object
	{
	public:

		auto weapon() -> remote_ptr<c_cweapon>
		{
			uint64_t p = memory::read<uint64_t>(self + 0x320);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_cweapon>)p;
		}
	};

	class c_ped_weapon_manager : public remote_object
	{
	public:
		auto equipped_weapon_info() -> remote_ptr<c_weapon_info>
		{
			uint64_t p = memory::read<uint64_t>(self + 0x68);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_weapon_info>)p;
		}

		auto equipped_weapon() -> remote_ptr<c_ped_equipped_weapon>
		{
			uint64_t p = memory::read<uint64_t>(self + 0x78);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_ped_equipped_weapon>)p;
		}

		auto active_weapon() -> remote_ptr<c_cweapon>
		{
			auto eq = equipped_weapon();
			if (!eq) return nullptr;
			return eq->weapon();
		}

		auto current_weapon_object() -> uint64_t
		{
			uint64_t p = memory::read<uint64_t>(self + 0x20);
			if (!is_valid_ptr(p)) return 0;
			return p;
		}
	};

	class c_dynamic_entity_component : public remote_object
	{
	public:
		auto collider_address() -> uint64_t
		{
			return memory::read<uint64_t>(self + 0x50);
		}
	};

	class c_ped : public remote_object
	{
	public:
		auto to_handle() -> int
		{
			uint64_t pool_global = game::offsets::funcs::script_guid_pool;
			if (!pool_global) return 0;

			uint64_t pool = memory::read<uint64_t>(pool_global);
			if (!pool) return 0;

			uint64_t arrays[2] = {};
			import::call::nt_read_virtual_memory(memory::def::process_handle, pool, arrays, sizeof(arrays), nullptr);
			const uint64_t entity_array = arrays[0];
			const uint64_t aux_array    = arrays[1];
			if (!entity_array || !aux_array) return 0;

			const uint64_t self = self;

			static std::atomic<uint64_t> cached_self { 0 };
			static std::atomic<int>      cached_idx  { -1 };

			const int ci = cached_idx.load(std::memory_order_relaxed);
			if (ci >= 0 && cached_self.load(std::memory_order_relaxed) == self
				&& memory::read<uint64_t>(entity_array + 8 + (uint64_t)ci * 0x10) == self)
			{
				return (ci << 8) | memory::read<uint8_t>(aux_array + ci);
			}

			constexpr int TOTAL = 40000;
			constexpr int CHUNK = 2048;
			std::vector<uint64_t> buf(CHUNK * 2);

			int found = -1;
			for (int base = 0; base < TOTAL; base += CHUNK)
			{
				const int n = (std::min)(CHUNK, TOTAL - base);
				SIZE_T got = 0;
				import::call::nt_read_virtual_memory(memory::def::process_handle, (entity_array + (uint64_t)base * 0x10), buf.data(), (size_t)n * 0x10, &got);
				const int have = (int)(got / 0x10);
				for (int i = 0; i < have; ++i)
					if (buf[(size_t)i * 2 + 1] == self)
						found = base + i;
				if (have < n) break;
			}

			if (found < 0) return 0;

			cached_self.store(self, std::memory_order_relaxed);
			cached_idx.store(found, std::memory_order_relaxed);
			return (found << 8) | memory::read<uint8_t>(aux_array + found);
		}

		auto coordinates() -> vec3
		{
			return memory::read<vec3>(self + 0x90);
		}

		auto matrix() -> matrix4x4
		{
			return memory::read<matrix4x4>(self + 0x60);
		}

		auto forward() -> vec3
		{
			matrix4x4 m = matrix();
			return { m._21, m._22, m._23 };
		}

		auto model_info() -> remote_ptr<c_ped_model_info>
		{
			uint64_t p = memory::read<uint64_t>(self + 0x20);
			if (!is_valid_ptr(p)) return nullptr;

			return (remote_ptr<c_ped_model_info>)p;
		}

		auto extension_list() -> remote_ptr<c_extension_list>
		{
			return (remote_ptr<c_extension_list>)(self + game::offsets::is_vis::extension_list_off);
		}

		auto draw_handler() -> remote_ptr<c_draw_handler>
		{
			uint64_t p = memory::read<uint64_t>(self + 0x48);
			if (!is_valid_ptr(p)) return nullptr;

			return (remote_ptr<c_draw_handler>)p;
		}

		auto net_object() -> remote_ptr<c_net_object>
		{
			uint64_t p = memory::read<uint64_t>(self + game::offsets::is_vis::netobj_ptr);
			if (!is_valid_ptr(p)) return nullptr;

			return (remote_ptr<c_net_object>)p;
		}

		auto frag_inst() -> remote_ptr<c_frag_inst>
		{
			uint64_t p = memory::read<uint64_t>(self + 0x1430);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_frag_inst>)p;
		}

		auto player_info() -> remote_ptr<c_player_info>
		{
			uint64_t p = memory::read<uint64_t>(self + game::offsets::ped::state + 0x10);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_player_info>)p;
		}

		auto weapon_manager() -> remote_ptr<c_ped_weapon_manager>
		{
			uint64_t p = memory::read<uint64_t>(self + game::offsets::ped::state + 0x20);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_ped_weapon_manager>)p;
		}

		auto dynamic_component() -> remote_ptr<c_dynamic_entity_component>
		{
			uint64_t p = memory::read<uint64_t>(self + 0x50);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_dynamic_entity_component>)p;
		}

		auto velocity() -> vec3
		{
			auto dc = dynamic_component();
			if (!dc) return { 0.f, 0.f, 0.f };

			uint64_t coll = dc->collider_address();
			if (!is_valid_ptr(coll)) return { 0.f, 0.f, 0.f };

			return memory::read<vec3>(coll + 0x70);
		}

		auto bullet_speed() -> float
		{
			auto mgr = weapon_manager();
			if (!mgr) return 0.f;
			auto w = mgr->active_weapon();
			if (!w) return 0.f;
			auto wi = w->weapon_info();
			if (!wi) return 0.f;
			float s = wi->bullet_speed();
			if (s < 50.f || s > 10000.f) return 0.f;
			return s;
		}

		auto my_vehicle() -> remote_ptr<c_vehicle>
		{
			uint64_t p = memory::read<uint64_t>(self + 0x1530);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_vehicle>)p;
		}

		auto is_npc() -> bool
		{
			return player_info() == nullptr;
		}

		auto occlusion_flags() -> uint32_t
		{
			return memory::read<uint32_t>(self + 0xC0);
		}

		auto set_occlusion_flags(uint32_t v) -> void
		{
			memory::write<uint32_t>(self + 0xC0, v);
		}

		auto is_invisible_to_script() -> bool
		{
			uint64_t fn = game::offsets::is_vis::get_ext_id_func;
			if (!fn) return false;

			auto list = extension_list();
			auto ext  = list->find(fn);
			if (!ext) return false;

			return (ext->flags() & (1u << 2)) == 0;
		}

		auto is_invisible_cheat() -> bool
		{
			auto nob = net_object();
			if (!nob)
				return is_invisible_to_script();

			uint64_t naddr = (uint64_t)nob;

			uint8_t remote = memory::read<uint8_t>(naddr + game::offsets::is_vis::netobj_remote_byte);
			if ((remote & 1) && !(remote & 2))
				return true;

			uint8_t local_active = memory::read<uint8_t>(naddr + game::offsets::is_vis::netobj_override);
			if (local_active & 1)
			{
				uint8_t vis_byte = memory::read<uint8_t>(naddr + game::offsets::is_vis::netobj_visible_byte);
				uint8_t vis_bit  = (vis_byte >> game::offsets::is_vis::netobj_visible_shr) & 1u;
				if (vis_bit == 0)
					return true;
			}

			return is_invisible_to_script();
		}

		auto drawn_this_frame() -> bool
		{
			const uint64_t counter = game::offsets::is_vis::frame_count_addr;
			if (!counter) return true;

			const uint8_t last = memory::read<uint8_t>(self + game::offsets::is_vis::frame_visible_off);
			const uint8_t now  = memory::read<uint8_t>(counter);
			const int8_t  diff = (int8_t)(uint8_t)(now - last);
			return diff >= -1 && diff <= 2;
		}

		auto pixel_count() -> int
		{
			if (!self) return -1;

			uint64_t fw_draw_data = memory::read<uint64_t>(self + 0x48);
			if (!is_valid_ptr(fw_draw_data))
				return -1;

			uint32_t query_id = (uint32_t)memory::read<uint8_t>(fw_draw_data + 0x2B) & 0xFF;
			if (query_id == 0)
				return -1;

			uint64_t occ_base = game::offsets::occluded_queries_array;
			if (!occ_base || (occ_base & 0xFFFF) == 0)
				return -1;

			return memory::read<int>(occ_base + ((query_id - 1) * 0x80) + 0x78);
		}

		auto is_visible(int min_pixels = 100) -> bool
		{
			if (pixel_count() <= min_pixels) return false;
			return drawn_this_frame();
		}

		auto health() -> float
		{
			if (!game::offsets::health) return 0.f;
			return memory::read<float>(self + game::offsets::health);
		}

		auto max_health() -> float
		{
			if (!game::offsets::max_health) return 0.f;
			return memory::read<float>(self + game::offsets::max_health);
		}

		auto health_threshold() -> float
		{
			if (!game::offsets::health_threshold) return 0.f;
			return memory::read<float>(self + game::offsets::health_threshold);
		}

		auto armor() -> float
		{
			if (!game::offsets::armor) return 0.f;
			return memory::read<float>(self + game::offsets::armor);
		}

		auto set_health(float v) -> void
		{
			if (!game::offsets::health) return;
			memory::write<float>(self + game::offsets::health, v);
		}

		auto set_armor(float v) -> void
		{
			if (!game::offsets::armor) return;
			memory::write<float>(self + game::offsets::armor, v);
		}

		auto entity_type_dword() -> uint32_t
		{
			return memory::read<uint32_t>(self + game::offsets::ped::state);
		}

		auto death_state() -> uint32_t
		{
			return (entity_type_dword() >> 11) & 7;
		}

		auto is_dead() -> bool
		{
			return death_state() != 0;
		}

		auto is_combat_rolling() -> bool
		{
			constexpr int TASK_COMBAT_ROLL = 3;

			uint64_t intel = memory::read<uint64_t>(self + offsets::funcs::ped_intelligence);
			if (!is_valid_ptr(intel)) return false;

			uint64_t task = memory::read<uint64_t>(intel + offsets::funcs::ped_primary_task);
			for (int depth = 0; depth < 16 && is_valid_ptr(task); ++depth)
			{
				if (memory::read<int>(task + 0x8) == TASK_COMBAT_ROLL) return true;
				task = memory::read<uint64_t>(task + 0x10);
			}
			return false;
		}

		auto ped_type() -> uint32_t
		{
			return (entity_type_dword() << 11) >> 25;
		}

		auto is_npc_by_type() -> bool
		{
			if (player_info() != nullptr) return false;
			if (auto nob = net_object(); nob && nob->is_player()) return false;
			uint32_t flags = entity_type_dword();
			if (!flags) return false;
			return ((flags << 11) >> 25) != 2;
		}

		auto weapon_name() -> std::string
		{
			auto mgr = weapon_manager();
			if (!mgr) return std::string();

			auto info = mgr->equipped_weapon_info();
			if (!info) return std::string();

			return info->name();
		}

		auto is_male() -> int
		{
			if (!game::offsets::personality::table_ptr_addr)
				return -1;

			auto mi = model_info();
			if (!mi) return -1;

			int16_t idx = mi->personality_idx();
			if (idx < 0 || idx > 4096) return -1;

			uint64_t table = memory::read<uint64_t>(game::offsets::personality::table_ptr_addr);
			if (!is_valid_ptr(table)) return -1;

			return ((remote_ptr<c_ped_personality>)table)->is_male((uint16_t)idx);
		}

		auto gender_tag() -> std::string
		{
			int g = is_male();
			if (g == 1) return std::string(xor_a(" [M]"));
			if (g == 0) return std::string(xor_a(" [F]"));
			return std::string();
		}

		auto get_ped_config_flag(uint32_t idx) -> bool
		{
			if (idx >= 0x1CE) return false;
			constexpr uint32_t PED_CONFIG_FLAGS_STORAGE = 0x1444;
			uint64_t addr = self + PED_CONFIG_FLAGS_STORAGE + (idx >> 5) * 4u;
			uint32_t dw   = memory::read<uint32_t>(addr);
			return (dw & (1u << (idx & 31u))) != 0;
		}

		auto set_ped_config_flag(uint32_t idx, bool on) -> void
		{
			if (idx >= 0x1CE) return;
			constexpr uint32_t PED_CONFIG_FLAGS_STORAGE = 0x1444;
			uint64_t addr = self + PED_CONFIG_FLAGS_STORAGE + (idx >> 5) * 4u;
			uint32_t dw   = memory::read<uint32_t>(addr);
			uint32_t bit  = 1u << (idx & 31u);
			uint32_t nw   = on ? (dw | bit) : (dw & ~bit);
			if (nw != dw) memory::write<uint32_t>(addr, nw);
		}

		auto has_anti_hs() -> bool
		{
			return get_ped_config_flag(2u);
		}

		auto has_ghost() -> bool
		{
			if (get_ped_config_flag(43u))  return true;
			if (get_ped_config_flag(266u)) return true;
			if (get_ped_config_flag(423u)) return true;
			if (get_ped_config_flag(424u)) return true;
			return false;
		}

		auto has_anti_aim() -> bool { return has_ghost(); }
	};

	class c_vehicle_model_info : public remote_object
	{
	public:
		auto name_hash() -> uint32_t
		{
			return memory::read<uint32_t>(self + 0x18);
		}

		auto bbox_min() -> vec3
		{
			return memory::read<vec3>(self + 0x30);
		}

		auto bbox_max() -> vec3
		{
			return memory::read<vec3>(self + 0x40);
		}

		auto archetype_type_byte() -> uint8_t
		{
			return memory::read<uint8_t>(self + game::offsets::mi::archetype_byte);
		}

		auto is_vehicle() -> bool
		{
			return (archetype_type_byte() & 0x1F) == 5;
		}

		auto game_name() -> std::string
		{
			if (!is_vehicle())
				return std::string();

			char buf[16];
			memset(buf, 0, sizeof(buf));
			import::call::nt_read_virtual_memory(memory::def::process_handle, (self + game::offsets::mi::game_name), buf, 15, nullptr);
			buf[15] = 0;

			for (int i = 0; i < 16; i++)
			{
				char c = buf[i];
				if (c == 0)
					break;
				if (c < 0x20 || c > 0x7E)
				{
					buf[i] = 0;
					break;
				}
			}
			return std::string(buf);
		}

		auto make_name() -> std::string
		{
			if (!is_vehicle())
				return std::string();

			char buf[16];
			memset(buf, 0, sizeof(buf));
			import::call::nt_read_virtual_memory(memory::def::process_handle, (self + game::offsets::mi::make_name), buf, 15, nullptr);
			buf[15] = 0;

			for (int i = 0; i < 16; i++)
			{
				char c = buf[i];
				if (c == 0)
					break;
				if (c < 0x20 || c > 0x7E)
				{
					buf[i] = 0;
					break;
				}
			}
			return std::string(buf);
		}

		auto default_body_health_max() -> float
		{
			float v = memory::read<float>(self + game::offsets::mi::health_max);
			if (v < 1.f || v > 1.0e7f)
				return 1000.f;

			return v;
		}

		auto wheel_radius() -> float
		{
			float r = memory::read<float>(self + 0x488);
			if (r < 0.05f || r > 2.0f) return 0.35f;
			return r;
		}

		auto vehicle_type() -> uint32_t
		{
			return memory::read<uint32_t>(self + 0x4D8);
		}
	};

	class c_wheel : public remote_object
	{
	public:
		auto hierarchy_id() -> uint16_t
		{
			return memory::read<uint16_t>(self + game::offsets::wheel::hierarchy_id);
		}

		auto tire_health() -> float
		{
			return memory::read<float>(self + game::offsets::wheel::tire_health);
		}
	};

	class c_vehicle : public remote_object
	{
	public:
		auto coordinates() -> vec3
		{
			return memory::read<vec3>(self + 0x90);
		}

		auto matrix() -> matrix4x4
		{
			return memory::read<matrix4x4>(self + 0x60);
		}

		auto model_info() -> remote_ptr<c_vehicle_model_info>
		{
			uint64_t p = memory::read<uint64_t>(self + 0x20);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_vehicle_model_info>)p;
		}

		auto frag_inst() -> remote_ptr<c_frag_inst>
		{
			uint64_t p = memory::read<uint64_t>(self + 0x30);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_frag_inst>)p;
		}

		auto draw_handler() -> remote_ptr<c_draw_handler>
		{
			uint64_t p = memory::read<uint64_t>(self + 0x48);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_draw_handler>)p;
		}

		auto dynamic_component() -> remote_ptr<c_dynamic_entity_component>
		{
			uint64_t p = memory::read<uint64_t>(self + 0x50);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_dynamic_entity_component>)p;
		}

		auto velocity() -> vec3
		{
			auto dc = dynamic_component();
			if (!dc) return { 0.f, 0.f, 0.f };

			uint64_t coll = dc->collider_address();
			if (!is_valid_ptr(coll)) return { 0.f, 0.f, 0.f };

			return memory::read<vec3>(coll + 0x70);
		}

		auto occlusion_flags() -> uint32_t
		{
			return memory::read<uint32_t>(self + game::offsets::is_vis::ped_flags_off);
		}

		auto set_occlusion_flags(uint32_t v) -> void
		{
			memory::write<uint32_t>(self + game::offsets::is_vis::ped_flags_off, v);
		}

		auto is_visible(int min_pixels = 100) -> bool
		{
			uint64_t fw_draw_data = memory::read<uint64_t>(self + 0x48);
			if (fw_draw_data)
			{
				uint32_t query_id = memory::read<uint8_t>(fw_draw_data + 0x2B) & 0xFF;
				if (query_id)
					return memory::read<int>(game::offsets::occluded_queries_array + ((query_id - 1) * 0x80) + 0x78) > min_pixels;
			}
			return true;
		}

		auto health() -> float
		{
			return memory::read<float>(self + 0x280);
		}

		auto health_max() -> float
		{
			auto mi = model_info();
			if (!mi)
				return 1000.f;

			return mi->default_body_health_max();
		}

		auto is_dead() -> bool
		{
			return health() <= 0.f;
		}

		auto lock_state() -> uint32_t
		{
			return memory::read<uint32_t>(self + game::offsets::veh::lock_state);
		}

		auto set_lock_state(uint32_t v) -> void
		{
			memory::write<uint32_t>(self + game::offsets::veh::lock_state, v);
		}

		auto is_locked() -> bool
		{
			uint32_t s = lock_state();
			return s >= 2 && s <= 32;
		}

		auto is_unlocked() -> bool
		{
			return lock_state() == 1;
		}

		auto lock_tag() -> std::string
		{
			uint32_t s = lock_state();
			if (s == 1)              return std::string(xor_a(" [UNLOCKED]"));
			if (s >= 2 && s <= 32)   return std::string(xor_a(" [LOCK]"));
			return std::string();
		}

		auto license_plate() -> std::string
		{
			auto dh = draw_handler();
			if (!dh) return std::string();

			auto se = dh->shader_effect();
			if (!se) return std::string();

			return se->license_plate();
		}

		auto seat_count() -> uint8_t
		{
			return memory::read<uint8_t>(self + game::offsets::veh::seats_count);
		}

		auto driver_seat_index() -> uint8_t
		{
			return memory::read<uint8_t>(self + game::offsets::veh::seats_driver);
		}

		auto seat_occupier(uint8_t seat) -> remote_ptr<c_ped>
		{
			uint64_t p = memory::read<uint64_t>(self + game::offsets::veh::seats_array + (uint64_t)seat * 8);
			if (!is_valid_ptr(p)) return nullptr;
			return (remote_ptr<c_ped>)p;
		}

		auto driver() -> remote_ptr<c_ped>
		{
			uint8_t no   = seat_count();
			uint8_t didx = driver_seat_index();
			if (no == 0 || no > 32 || didx >= no) return nullptr;
			return seat_occupier(didx);
		}

		auto has_driver() -> bool
		{
			return driver() != nullptr;
		}

		auto has_any_occupant() -> bool
		{
			uint8_t no = seat_count();
			if (no == 0 || no > 32) return false;
			for (uint8_t i = 0; i < no; i++)
				if (seat_occupier(i) != nullptr)
					return true;
			return false;
		}

		auto wheel_count() -> uint32_t
		{
			uint32_t n = memory::read<uint32_t>(self + game::offsets::veh::wheels_count);
			if (n > 24) return 0;
			return n;
		}

		auto wheel(uint32_t i) -> remote_ptr<c_wheel>
		{
			uint64_t arr = memory::read<uint64_t>(self + game::offsets::veh::wheels_array);
			if (!is_valid_ptr(arr)) return nullptr;

			uint64_t w = memory::read<uint64_t>(arr + (uint64_t)i * 8);
			if (!is_valid_ptr(w)) return nullptr;

			return (remote_ptr<c_wheel>)w;
		}

		auto tire_health(uint32_t i) -> float
		{
			auto w = wheel(i);
			if (!w) return 1000.f;
			return w->tire_health();
		}

		auto distance_to(const vec3& other) -> float
		{
			vec3 me = coordinates();
			float dx = me.x - other.x, dy = me.y - other.y, dz = me.z - other.z;
			return sqrtf(dx * dx + dy * dy + dz * dz);
		}

		auto vehicle_damage() -> uint64_t
		{
			return self + game::offsets::veh::damage_off;
		}

		auto engine_health() -> float
		{
			return memory::read<float>(self + game::offsets::veh::engine_health);
		}

		auto set_engine_health(float v) -> void
		{
			memory::write<float>(self + game::offsets::veh::engine_health, v);
		}

		auto set_body_health(float v) -> void
		{
			memory::write<float>(self + 0x280, v);
		}

		auto set_engine_state(uint8_t v) -> void
		{
			memory::write<uint8_t>(self + game::offsets::veh::engine_state, v);
		}

		auto start_engine() -> void
		{
			set_engine_state(0x17);
		}

		auto handling_data() -> uint64_t
		{
			uint64_t p = memory::read<uint64_t>(self + 0x960);
			if (!is_valid_ptr(p)) return 0;
			return p;
		}

		auto repair() -> void
		{
			start_engine();
		}
	};

	class c_ped_list : public remote_object
	{
	public:
		auto ped(int index) -> remote_ptr<c_ped>
		{
			return (remote_ptr<c_ped>)memory::read<uint64_t>(self + (index * 0x10));
		}

		auto read_all(uint32_t max, std::vector<remote_ptr<c_ped>>& out) -> void
		{

			if (max > 4096) max = 4096;
			std::vector<uint64_t> raw((size_t)max * 2, 0);

			SIZE_T got = 0;
			import::call::nt_read_virtual_memory(memory::def::process_handle, (uintptr_t)self, raw.data(), max * 0x10, &got);

			uint32_t got_entries = (uint32_t)(got / 0x10);
			if (got_entries > max) got_entries = max;

			out.clear();
			out.reserve(got_entries);
			for (uint32_t i = 0; i < got_entries; i++)
			{
				remote_ptr<c_ped> p = (remote_ptr<c_ped>)raw[i * 2];
				if (is_valid_ptr((uint64_t)p)) out.push_back(p);
			}
		}
	};

	class c_vehicle_list : public remote_object
	{
	public:
		auto vehicle(int index) -> remote_ptr<c_vehicle>
		{
			return (remote_ptr<c_vehicle>)memory::read<uint64_t>(self + (index * 0x10));
		}

		auto read_all(uint32_t max, std::vector<remote_ptr<c_vehicle>>& out) -> void
		{
			if (max > 4096) max = 4096;
			std::vector<uint64_t> raw((size_t)max * 2, 0);

			SIZE_T got = 0;
			import::call::nt_read_virtual_memory(memory::def::process_handle, (uintptr_t)self, raw.data(), max * 0x10, &got);

			uint32_t got_entries = (uint32_t)(got / 0x10);
			if (got_entries > max) got_entries = max;

			out.clear();
			out.reserve(got_entries);
			for (uint32_t i = 0; i < got_entries; i++)
			{
				remote_ptr<c_vehicle> v = (remote_ptr<c_vehicle>)raw[i * 2];
				if (is_valid_ptr((uint64_t)v)) out.push_back(v);
			}
		}
	};

	class c_ped_interface : public remote_object
	{
	public:
		auto ped_list() -> remote_ptr<c_ped_list>
		{
			return (remote_ptr<c_ped_list>)memory::read<uint64_t>(self + 0x100);
		}

		auto ped_maximum() -> uint32_t
		{
			return memory::read<uint32_t>(self + 0x108);
		}
	};

	class c_vehicle_interface : public remote_object
	{
	public:
		auto vehicle_list() -> remote_ptr<c_vehicle_list>
		{
			return (remote_ptr<c_vehicle_list>)memory::read<uint64_t>(self + 0x180);
		}

		auto vehicle_maximum() -> uint32_t
		{
			return memory::read<uint32_t>(self + 0x188);
		}
	};

	class c_replay_interface : public remote_object
	{
	public:
		static auto find() -> uint64_t
		{
			if (uint64_t result = memory::impl::pattern_scan(xor_a("48 8D 0D ? ? ? ? 4C 8B ? 40 8A D5 C7 00 4C 00 00 00"), 0))
				return memory::resolve_rip(result);

			if (uint64_t result = memory::impl::pattern_scan(xor_a("48 8B 05 ? ? ? ? 66 89 0D ? ? ? ? 4C 89 2C D0"), 0))
				return memory::resolve_rip(result);

			return 0;
		}

		auto vehicle_interface() -> remote_ptr<c_vehicle_interface>
		{
			return (remote_ptr<c_vehicle_interface>)memory::read<uint64_t>(self + 0x10);
		}

		auto ped_interface() -> remote_ptr<c_ped_interface>
		{
			return (remote_ptr<c_ped_interface>)memory::read<uint64_t>(self + 0x18);
		}
	};

	class c_view_port : public remote_object
	{
	public:
		static auto find() -> uint64_t
		{
			uint64_t result = memory::impl::pattern_scan(xor_a("48 8B 15 ? ? ? ? 48 8D 2D ? ? ? ? 48 8B CD"), 0);
			if (!result)
				return 0;

			return memory::resolve_rip(result);
		}

		static auto frame_matrix() -> const matrix4x4*
		{
			static int       cached_frame = -1;
			static matrix4x4 cached_m     { };
			static bool      cache_valid  = false;

			int cur = ImGui::GetFrameCount();
			if (cur != cached_frame)
			{
				cached_frame = cur;

				uint64_t vp = memory::read<uint64_t>(game::offsets::viewport);
				cache_valid = vp != 0;

				if (cache_valid)
					cached_m = memory::read<matrix4x4>(vp + 0x24C);
			}

			return cache_valid ? &cached_m : nullptr;
		}

		static auto live_matrix(matrix4x4& out) -> bool
		{
			static std::mutex                            mtx;
			static std::chrono::steady_clock::time_point stamp {};
			static matrix4x4                             cached {};
			static bool                                  valid = false;

			const auto now = std::chrono::steady_clock::now();

			std::lock_guard g(mtx);
			if (now - stamp >= std::chrono::milliseconds(1))
			{
				stamp = now;

				const uint64_t vp = memory::read<uint64_t>(game::offsets::viewport);
				valid = vp != 0;
				if (valid)
					cached = memory::read<matrix4x4>(vp + 0x24C);
			}

			if (valid) out = cached;
			return valid;
		}

		static auto world_to_screen(vec3 pos, bool& on_screen) -> ImVec2
		{
			on_screen = false;

			const matrix4x4* pm = frame_matrix();
			if (!pm)
				return ImVec2(0, 0);

			return project(*pm, pos, on_screen);
		}

		static auto world_to_screen_now(vec3 pos, bool& on_screen) -> ImVec2
		{
			on_screen = false;

			matrix4x4 m;
			if (!live_matrix(m))
				return ImVec2(0, 0);

			return project(m, pos, on_screen);
		}

		static auto project(const matrix4x4& m, vec3 pos, bool& on_screen) -> ImVec2
		{
			on_screen = false;

			float sx = m._12 * pos.x + m._22 * pos.y + m._32 * pos.z + m._42;
			float sy = m._13 * pos.x + m._23 * pos.y + m._33 * pos.z + m._43;
			float sz = m._14 * pos.x + m._24 * pos.y + m._34 * pos.z + m._44;

			if (sz <= 0.1f)
				return ImVec2(0, 0);

			sz = 1.0f / sz;
			sx *= sz;
			sy *= sz;

			ImVec2 display = ImGui::GetIO().DisplaySize;

			on_screen = true;
			return ImVec2(
				display.x * 0.5f + (0.5f * sx * display.x + 0.5f),
				display.y * 0.5f - (0.5f * sy * display.y + 0.5f)
			);
		}
	};

	class c_camera : public remote_object
	{
	public:
		static auto find() -> uint64_t
		{
			if (uint64_t result = memory::impl::pattern_scan(xor_a("48 8B D0 48 85 C9 74 ? 48 8B D1 EB ? 48 8B 05 ? ? ? ? 48 85 C0 74 ? 4C 8B 80"), 0))
				return memory::resolve_rip(result + 0xD);

			if (uint64_t result = memory::impl::pattern_scan(xor_a("48 8B 05 ? ? ? ? 38 98 ? ? ? ? 8A C3"), 0))
				return memory::resolve_rip(result);

			return 0;
		}
	};

	class c_world : public remote_object
	{
	public:
		static auto find() -> uint64_t
		{
			uint64_t result = memory::impl::pattern_scan(xor_a("48 8B 05 ? ? ? ? 33 D2 48 8B 40 08 8A CA 48 85 C0 74 16 48 8B"), 0);
			if (!result)
				return 0;

			return memory::resolve_rip(result);
		}

		auto local_player() -> remote_ptr<c_ped>
		{
			return (remote_ptr<c_ped>)memory::read<uint64_t>(self + 0x8);
		}
	};
}
