#pragma once
#include <cstdint>
#include <unordered_map>
#include <variant>
#include <array>
#include <vector>
#include <string>
#include <string_view>
#include <functional>
#include <mutex>
#include <memory>

struct config_string_hash
{
    using is_transparent = void;
    size_t operator()(std::string_view s) const noexcept { return std::hash<std::string_view>{}(s); }
    size_t operator()(const std::string& s) const noexcept { return std::hash<std::string_view>{}(s); }
    size_t operator()(const char* s) const noexcept { return std::hash<std::string_view>{}(std::string_view{s}); }
};

struct key_data_t
{
    int key;
    int mode;
};

struct checkbox_t
{
    std::string name;
    bool callback;
    bool keybind;
    key_data_t key_data;
    bool stored_value;
    bool is_active = false;
};

template <typename T>
struct slider_data
{
    std::string name;
    T callback;
    T min;
    T max;
    std::string format;
};

template <typename T>
struct range_data
{
    std::string name;
    T callback;
    T callback_two;
    T min;
    T max;
    T range;
    std::string format;
};

template <typename T>
struct dropdown_data
{
    std::string name;
    T callback;
    std::vector<std::string> items;
    // Permanent named flags for multi-dropdowns. Indices never escape the
    // process; the cloud wire stores these strings so inserting a new bone or
    // target in a later build cannot shift an existing selection.
    std::vector<std::string> flags;
};

struct color_edit_t
{
    std::string name;
    std::array<float, 4> color;
    bool alpha;
};

enum config_type
{
    checkbox_type,
    slider_int_type,
    slider_float_type,
    range_int_type,
    range_float_type,
    dropdown_type,
    multi_dropdown_type,
    color_edit_type
};

using string_t = std::vector<std::string>;
using bool_t = std::vector<bool>;
using col_t = std::array<float, 4>;

using slider_int_t = slider_data<int>;
using slider_float_t = slider_data<float>;
using range_int_t = range_data<int>;
using range_float_t = range_data<float>;
using dropdown_t = dropdown_data<int>;
using multi_dropdown_t = dropdown_data<bool_t>;
using config_variant = std::variant<checkbox_t, slider_int_t, slider_float_t, range_int_t, range_float_t, dropdown_t, multi_dropdown_t, color_edit_t>;

std::string cloud_slug_for_label(const std::string& label);
std::string cloud_flag_for_item(const std::string& item);

class c_config
{
public:

    void init_config();

    template <typename T>
    T& get(const std::string& name) { return std::get<T>(options[name]); }

    template <typename T>
    T* fill(std::string_view name)
    {
        auto it = options.find(name);
        if (it == options.end()) return nullptr;
        return std::get_if<T>(&it->second);
    }

    void process_keybinds();

    struct action_keybind_t
    {
        std::string config_key;
        void      (*fire)();
    };

    std::vector<action_keybind_t> action_keybinds;

    void register_action_keybind(const std::string& key, void (*fn)())
    {
        action_keybinds.push_back({ key, fn });
    }

    std::vector<std::pair<std::string, int>> order;

    std::unordered_map<std::string, config_variant, config_string_hash, std::equal_to<>>& all_options() { return options; }

    // Cloud Configs v2: schema 2 document, semantic slugs, separate binds,
    // named string-set flags, clamping, migration, and unknown-key retention.
    std::unordered_map<std::string, std::string> slug_by_label;
    std::unordered_map<std::string, std::string> label_by_slug;
    std::vector<std::pair<std::string, std::string>> unknown_settings; // slug -> JSON
    std::unordered_map<std::string, std::vector<std::string>> preserved_flags;

    std::string serialize_cloud(const std::string& product, uint64_t min_runtime, bool include_binds) const;
    bool deserialize_cloud(const std::string& json, bool keep_current_binds, std::string* error = nullptr);

private:

    template <typename, typename = void>
    struct has_keybind : std::false_type {};

    template <typename T>
    struct has_keybind<T, std::void_t<decltype(std::declval<T>().keybind)>> : std::true_type {};

    template <typename T, typename... Args>
    void add_option(const std::string& name, Args&&... args)
    {
        static bool reserved = false;
        if (!reserved) { options.reserve(1024); reserved = true; }
        T option{ name, std::forward<Args>(args)... };
        options[name] = option;
        order.push_back({ name, get_type<T>() });
        const std::string slug = cloud_slug_for_label(name);
        slug_by_label[name] = slug;
        label_by_slug[slug] = name;
        if constexpr (std::is_same_v<T, multi_dropdown_t>)
        {
            auto* md = std::get_if<multi_dropdown_t>(&options[name]);
            if (md)
            {
                md->flags.clear();
                for (const auto& item : md->items)
                    md->flags.push_back(cloud_flag_for_item(item));
            }
        }
        if constexpr (std::is_same_v<T, checkbox_t>)
        {
            auto* cb = std::get_if<checkbox_t>(&options[name]);
            if (cb)
                keybound_boxes.push_back(cb);
        }
    }

    template <typename T>
    int get_type() const
    {
        if constexpr (std::is_same_v<T, checkbox_t>) return checkbox_type;
        if constexpr (std::is_same_v<T, slider_int_t>) return slider_int_type;
        if constexpr (std::is_same_v<T, slider_float_t>) return slider_float_type;
        if constexpr (std::is_same_v<T, range_int_t>) return range_int_type;
        if constexpr (std::is_same_v<T, range_float_t>) return range_float_type;
        if constexpr (std::is_same_v<T, dropdown_t>) return dropdown_type;
        if constexpr (std::is_same_v<T, multi_dropdown_t>) return multi_dropdown_type;
        if constexpr (std::is_same_v<T, color_edit_t>) return color_edit_type;
    }

    std::unordered_map<std::string, config_variant, config_string_hash, std::equal_to<>> options;

public:
    std::vector<checkbox_t*> keybound_boxes;
};

inline std::unique_ptr<c_config> cfg = std::make_unique<c_config>();
