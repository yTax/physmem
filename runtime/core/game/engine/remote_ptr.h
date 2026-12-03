#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

namespace game {

// Forward declarations let headers use remote_ptr<T> before classes.h is
// included. The arrow proxy needs the complete T only at the call site.
class c_extension;
class c_extension_list;
class c_net_object;
class c_custom_shader_effect_vehicle;
class c_draw_handler;
class c_skeleton_data;
class c_skeleton;
class c_frag_type;
class c_frag_inst;
class c_ped_personality;
class c_ped_model_info;
class c_player_info;
class c_weapon_info;
class c_cweapon_info;
class c_cweapon;
class c_ped_equipped_weapon;
class c_ped_weapon_manager;
class c_dynamic_entity_component;
class c_ped;
class c_vehicle_model_info;
class c_wheel;
class c_vehicle;
class c_ped_list;
class c_vehicle_list;
class c_ped_interface;
class c_vehicle_interface;
class c_replay_interface;
class c_view_port;
class c_camera;
class c_world;

// Remote classes are never instantiated as real game objects. They are small
// proxy shells whose only state is the 64-bit address in FiveM. The arrow
// proxy keeps ped->field() syntax while storing an 8-byte address on Win32.
struct remote_object {
    uint64_t self = 0;
};

template <typename T>
struct remote_ptr {
    uint64_t addr = 0;

    remote_ptr() = default;
    remote_ptr(uint64_t address) : addr(address) {}
    remote_ptr(std::nullptr_t) : addr(0) {}

    struct arrow_proxy {
        T obj;
        T *operator->() { return &obj; }
    };

    arrow_proxy operator->() const {
        arrow_proxy proxy;
        proxy.obj.self = addr;
        return proxy;
    }

    explicit operator bool() const { return addr != 0; }
    operator uint64_t() const { return addr; }

    bool operator==(const remote_ptr &other) const {
        return addr == other.addr;
    }
    bool operator!=(const remote_ptr &other) const {
        return addr != other.addr;
    }
    bool operator<(const remote_ptr &other) const {
        return addr < other.addr;
    }

    friend bool operator==(const remote_ptr &p, std::nullptr_t) {
        return p.addr == 0;
    }
    friend bool operator!=(const remote_ptr &p, std::nullptr_t) {
        return p.addr != 0;
    }
    friend bool operator==(std::nullptr_t, const remote_ptr &p) {
        return p.addr == 0;
    }
    friend bool operator!=(std::nullptr_t, const remote_ptr &p) {
        return p.addr != 0;
    }
};

static_assert(sizeof(remote_ptr<void>) == 8, "remote_ptr must stay 64-bit");

} // namespace game

namespace std {
template <typename T>
struct hash<game::remote_ptr<T>> {
    size_t operator()(const game::remote_ptr<T> &p) const noexcept {
        return hash<uint64_t>{}(static_cast<uint64_t>(p));
    }
};
} // namespace std
