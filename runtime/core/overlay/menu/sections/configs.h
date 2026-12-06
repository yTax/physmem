#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>

#include <core/overlay/menu/sections/friends_data.h>
#include <core/overlay/menu/sections/enemies_data.h>
#include <core/overlay/menu/helpers/cloud_configs.h>
#include "runtime_session.h"
#include <ytxw/mapper.h>
#include <vector>

namespace sections
{
	namespace configs
	{

		namespace backend
		{
			// Cloud Configs v2 owns every profile. Nothing is written to the
			// registry; -Dev builds use a local dev-configs.json file.
			struct entry_t
			{
				uint16_t    slot      = 0;
				bool        favorite  = false;
				bool        autoload  = false;
				bool        marketplace = false;
				bool        update_available = false;
				int         revision = 0;
				int         pinned_revision = 0;
				uint64_t    created   = 0;
				uint64_t    modified  = 0;
				std::string name;
				std::string id;
				std::string share_code;
				std::string description;
				std::string visibility;
				std::string body;
				int         keybind   = 0;
			};

			inline std::mutex              cache_mu;
			inline std::mutex              refresh_mu;
			inline std::vector<entry_t>    cache;
			inline uint64_t                cache_at = 0;
			inline std::string             last_error;
			inline std::string             active_config_id;
			inline std::string             active_config_name;
			inline std::string             last_saved_body;
			inline uint64_t                last_autosave_ms = 0;
			inline uint64_t                last_autosave_check_ms = 0;
			inline std::atomic<bool>       autosave_in_flight { false };
			inline std::atomic<bool>       final_save_pending { false };
			inline std::atomic<bool>       autoload_ready { false };
			inline std::atomic<bool>       autoload_fetched { false };
			inline std::atomic<bool>       autoload_started { false };
			inline HANDLE                  autoload_thread = nullptr;
			inline bool                    pending_autoload_has_entry = false;
			inline cloud_configs::Entry    pending_autoload_entry{};
			inline bool                    keep_binds = true;
			inline std::unordered_map<std::string, int> profile_keybinds;
			inline std::atomic<bool>       stopping { false };
			inline std::atomic<bool>       refreshing { false };
			inline HANDLE                  refresh_thread = nullptr;
			inline std::mutex              mutation_mu;
			inline std::condition_variable mutation_cv;
			inline std::deque<std::function<void()>> mutation_jobs;
			inline HANDLE                  mutation_thread = nullptr;
			inline DWORD                   mutation_tid = 0;
			inline bool                    mutation_quit = false;

			inline DWORD WINAPI mutation_main(LPVOID)
			{
				for (;;)
				{
					std::function<void()> job;
					{
						std::unique_lock<std::mutex> lock(mutation_mu);
						mutation_cv.wait(lock, [] {
							return mutation_quit || !mutation_jobs.empty();
						});
						if (mutation_jobs.empty() && mutation_quit) return 0;
						job = std::move(mutation_jobs.front());
						mutation_jobs.pop_front();
					}
					job();
				}
			}

			inline auto post_mutation(std::function<void()> job) -> bool
			{
				if (stopping.load(std::memory_order_acquire)) return false;
				{
					std::lock_guard<std::mutex> lock(mutation_mu);
					if (mutation_quit || stopping.load(std::memory_order_acquire)) return false;
					if (!mutation_thread)
					{
						DWORD tid = 0;
						mutation_thread = CreateThread(nullptr, 0, mutation_main, nullptr, 0, &tid);
						if (!mutation_thread) return false;
						mutation_tid = tid;
					}
					mutation_jobs.push_back(std::move(job));
				}
				mutation_cv.notify_one();
				return true;
			}

			inline auto now_epoch() -> uint64_t
			{
				return (uint64_t)std::time(nullptr);
			}

			inline auto set_error(const std::string& err) -> void
			{
				std::lock_guard<std::mutex> lk(cache_mu);
				last_error = err;
			}

			inline auto get_error() -> std::string
			{
				std::lock_guard<std::mutex> lk(cache_mu);
				return last_error;
			}

			inline auto clear_error() -> void
			{
				std::lock_guard<std::mutex> lk(cache_mu);
				last_error.clear();
			}

			inline auto invalidate() -> void
			{
				std::lock_guard<std::mutex> lk(cache_mu);
				cache_at = 0;
			}

			inline auto to_entry(const cloud_configs::Entry& e) -> entry_t
			{
				entry_t r;
				r.name             = e.title.empty() ? e.id : e.title;
				r.id               = e.id;
				r.share_code       = e.share_code;
				r.description      = e.description;
				r.visibility       = e.visibility;
				r.body             = e.body;
				r.favorite         = e.favorite;
				r.autoload         = e.autoload;
				r.marketplace      = e.marketplace;
				r.update_available = e.update_available;
				r.revision         = e.revision;
				r.pinned_revision  = e.pinned_revision;
				r.created          = now_epoch();
				r.modified         = r.created;
				return r;
			}

			inline auto refresh(bool include_library) -> bool
			{
				if (stopping.load(std::memory_order_acquire)) return false;
				std::lock_guard<std::mutex> refresh_lock(refresh_mu);
				std::vector<cloud_configs::Entry> owned;
				std::string err;
				if (!cloud_configs::list(&owned, &err))
				{
					std::lock_guard<std::mutex> lk(cache_mu);
					last_error = err;
					cache_at = (uint64_t)GetTickCount64();
					return false;
				}
				std::vector<cloud_configs::Entry> lib;
				if (include_library && !stopping.load(std::memory_order_acquire))
				{
					cloud_configs::library(&lib, &err);
				}
				std::vector<entry_t> next;
				next.reserve(owned.size() + lib.size());
				for (const auto& e : owned) next.push_back(to_entry(e));
				for (auto& e : lib)
				{
					e.marketplace = true;
					next.push_back(to_entry(e));
				}
				{
					std::lock_guard<std::mutex> lk(cache_mu);
					for (auto& r : next)
					{
						auto kb = profile_keybinds.find(r.name);
						if (kb != profile_keybinds.end()) r.keybind = kb->second;
					}
					cache = std::move(next);
					cache_at = (uint64_t)GetTickCount64();
				}
				clear_error();
				return true;
			}

			inline auto request_refresh_async() -> void
			{
				if (stopping.load(std::memory_order_acquire)) return;
				if (runtime_session::get().dev)
				{
					refresh(true);
					return;
				}
				bool expected = false;
				if (!refreshing.compare_exchange_strong(expected, true)) return;
				{
					std::lock_guard<std::mutex> lk(cache_mu);
					if (stopping.load(std::memory_order_acquire))
					{
						refreshing.store(false, std::memory_order_release);
						return;
					}
					if (refresh_thread)
					{
						if (WaitForSingleObject(refresh_thread, 0) == WAIT_OBJECT_0)
						{
							CloseHandle(refresh_thread);
							refresh_thread = nullptr;
						}
						else
						{
							refreshing.store(false, std::memory_order_release);
							return;
						}
					}
					refresh_thread = CreateThread(nullptr, 0, [](LPVOID) -> DWORD {
						refresh(true);
						refreshing.store(false, std::memory_order_release);
						return 0;
					}, nullptr, 0, nullptr);
					if (!refresh_thread)
						refreshing.store(false, std::memory_order_release);
				}
			}

			// Signals stop, cancels in-flight WinHTTP handles, and joins both
			// background threads within timeout_ms. Returns true only when
			// neither thread is still running inside mapped memory.
			inline auto shutdown(uint32_t timeout_ms) -> bool
			{
				stopping.store(true, std::memory_order_release);
				HANDLE m_handle = nullptr;
				DWORD m_tid = 0;
				{
					std::lock_guard<std::mutex> lock(mutation_mu);
					// Let the worker drain already-queued saves before it exits;
					// post_mutation() rejects new work once stopping is set.
					mutation_quit = true;
					m_handle = mutation_thread;
					m_tid = mutation_tid;
				}
				mutation_cv.notify_all();
				ytxw::mapper::ClosePanicHandles();

				bool mutation_done = true;
				if (m_handle && m_tid != GetCurrentThreadId())
				{
					if (WaitForSingleObject(m_handle, (DWORD)timeout_ms) == WAIT_OBJECT_0)
					{
						std::lock_guard<std::mutex> lock(mutation_mu);
						if (mutation_thread == m_handle)
						{
							CloseHandle(mutation_thread);
							mutation_thread = nullptr;
							mutation_tid = 0;
						}
					}
					else
					{
						mutation_done = false;
					}
				}

				HANDLE r_handle = nullptr;
				{
					std::lock_guard<std::mutex> lk(cache_mu);
					r_handle = refresh_thread;
				}
				bool refresh_done = true;
				if (r_handle)
				{
					if (WaitForSingleObject(r_handle, (DWORD)timeout_ms) == WAIT_OBJECT_0)
					{
						std::lock_guard<std::mutex> lk(cache_mu);
						if (refresh_thread == r_handle)
						{
							CloseHandle(refresh_thread);
							refresh_thread = nullptr;
						}
					}
					else
					{
						refresh_done = false;
					}
				}
				HANDLE a_handle = nullptr;
				{
					std::lock_guard<std::mutex> lk(cache_mu);
					a_handle = autoload_thread;
				}
				bool autoload_done_now = true;
				if (a_handle)
				{
					if (WaitForSingleObject(a_handle, (DWORD)timeout_ms) == WAIT_OBJECT_0)
					{
						std::lock_guard<std::mutex> lk(cache_mu);
						if (autoload_thread == a_handle)
						{
							CloseHandle(autoload_thread);
							autoload_thread = nullptr;
						}
					}
					else
					{
						autoload_done_now = false;
					}
				}
				return mutation_done && refresh_done && autoload_done_now;
			}

			inline auto ensure_cache() -> void
			{
				uint64_t at = 0;
				{
					std::lock_guard<std::mutex> lk(cache_mu);
					at = cache_at;
				}
				uint64_t now = (uint64_t)GetTickCount64();
				if (at && now - at < 4000) return;
				request_refresh_async();
			}

			inline auto load_index() -> std::vector<entry_t>
			{
				ensure_cache();
				std::lock_guard<std::mutex> lk(cache_mu);
				return cache;
			}

			inline auto peek_index() -> std::vector<entry_t>
			{
				std::lock_guard<std::mutex> lk(cache_mu);
				return cache;
			}

			inline auto find_by_name(std::vector<entry_t>& idx, const std::string& name) -> entry_t*
			{
				for (auto& e : idx) if (e.name == name) return &e;
				return nullptr;
			}

			inline auto serialize_current() -> std::string
			{
				return cfg->serialize_cloud(runtime_session::get().product,
					runtime_session::get().version_code, true);
			}

			inline auto deserialize_apply(const std::string& body, bool marketplace) -> bool
			{
				const bool keep = marketplace ? keep_binds : false;
				std::string err;
				if (!cfg->deserialize_cloud(body, keep, &err)) { set_error(err); return false; }
				return true;
			}

			inline auto lookup_entry(const std::string& name, cloud_configs::Entry* out) -> bool
			{
				std::string err;
				auto idx = peek_index();
				auto e = find_by_name(idx, name);
				if (e)
				{
					if (!e->body.empty())
					{
						out->id               = e->id;
						out->share_code       = e->share_code;
						out->title            = e->name;
						out->description      = e->description;
						out->visibility       = e->visibility;
						out->body             = e->body;
						out->favorite         = e->favorite;
						out->autoload         = e->autoload;
						out->marketplace      = e->marketplace;
						out->update_available = e->update_available;
						out->revision         = e->revision;
						out->pinned_revision  = e->pinned_revision;
						return true;
					}
					if (!e->id.empty() && !e->marketplace)
					{
						if (!cloud_configs::get(e->id, out, &err)) { set_error(err); return false; }
						out->marketplace = false;
						return true;
					}
				}
				if (!cloud_configs::get(name, out, &err)) { set_error(err); return false; }
				return true;
			}

			inline auto upsert_cached_entry(const entry_t& in) -> void
			{
				std::lock_guard<std::mutex> lk(cache_mu);
				for (auto& existing : cache)
				{
					if (!in.id.empty() && existing.id == in.id)
					{
						existing = in;
						return;
					}
				}
				cache.insert(cache.begin(), in);
			}

			inline auto save_config(const std::string& name, bool* out_created = nullptr) -> bool
			{
				if (name.empty()) return false;
				cloud_configs::Entry in;
				auto idx = peek_index();
				auto existing = find_by_name(idx, name);
				std::string save_title = name;
				bool created = existing == nullptr || existing->marketplace;
				if (existing && existing->marketplace)
				{
					std::string base = name + " (copy)";
					save_title = base;
					for (int suffix = 2; find_by_name(idx, save_title) != nullptr && suffix < 50; ++suffix)
						save_title = base + " " + std::to_string(suffix);
				}
				else if (existing)
				{
					in.id = existing->id;
					in.autoload = existing->autoload;
					in.favorite = existing->favorite;
					in.description = existing->description;
					in.visibility = existing->visibility;
				}
				in.title = save_title;
				if (in.visibility.empty()) in.visibility = "private";
				in.autoload = true;
				in.body = serialize_current();
				if (out_created) *out_created = created;
				{
					std::lock_guard<std::mutex> lk(cache_mu);
					// Only start the cooldown here. last_saved_body is updated
					// after the cloud write succeeds so a failed save retries.
					last_autosave_ms = (uint64_t)GetTickCount64();
				}

				return post_mutation([in]()
				{
					cloud_configs::Entry saved;
					std::string err;
					if (!cloud_configs::save(in, &saved, &err))
					{
						set_error(err);
						request_refresh_async();
						return;
					}
					saved.marketplace = false;
					saved.autoload = true;
					entry_t cached = to_entry(saved);
					{
						std::lock_guard<std::mutex> lk(cache_mu);
						auto kb = profile_keybinds.find(cached.name);
						if (kb != profile_keybinds.end()) cached.keybind = kb->second;
						for (auto& item : cache)
							if (!item.marketplace) item.autoload = false;
						active_config_id = cached.id;
						active_config_name = cached.name;
						last_saved_body = in.body;
					}
					autoload_ready.store(true, std::memory_order_release);
					upsert_cached_entry(cached);
					clear_error();
					invalidate();
					request_refresh_async();
				});
			}

			inline auto sync_config(const std::string& name) -> bool
			{
				auto idx = peek_index();
				auto e = find_by_name(idx, name);
				if (!e || !e->marketplace || e->id.empty()) return false;
				const std::string id = e->id;
				return post_mutation([id]()
				{
					cloud_configs::Entry synced;
					std::string err;
					if (!cloud_configs::sync_library(id, &synced, &err))
					{
						set_error(err);
						return;
					}
					synced.marketplace = true;
					entry_t cached = to_entry(synced);
					{
						std::lock_guard<std::mutex> lk(cache_mu);
						auto kb = profile_keybinds.find(cached.name);
						if (kb != profile_keybinds.end()) cached.keybind = kb->second;
					}
					upsert_cached_entry(cached);
					invalidate();
					request_refresh_async();
				});
			}

			inline auto set_autoload(const std::string& name, bool on) -> bool;

			inline auto load_config(const std::string& name) -> bool
			{
				cloud_configs::Entry e;
				if (!lookup_entry(name, &e)) return false;
				if (!deserialize_apply(e.body, e.marketplace)) return false;

				const std::string snapshot = serialize_current();
				if (!e.marketplace)
				{
					const std::string resolved_name = e.title.empty() ? name : e.title;
					{
						std::lock_guard<std::mutex> lk(cache_mu);
						active_config_id = e.id;
						active_config_name = resolved_name;
						last_saved_body = snapshot;
					}
					autoload_ready.store(true, std::memory_order_release);
					if (!e.autoload && !e.id.empty())
						set_autoload(resolved_name, true);
				}
				else
				{
					// Previewing a Marketplace config must not be written back
					// into the active profile by the autosave timer.
					std::lock_guard<std::mutex> lk(cache_mu);
					last_saved_body = snapshot;
				}
				clear_error();
				return true;
			}

			inline auto delete_config(const std::string& name) -> bool
			{
				auto idx = peek_index();
				auto e = find_by_name(idx, name);
				if (!e) return false;
				const std::string id = e->id;
				{
					std::lock_guard<std::mutex> lk(cache_mu);
					if (active_config_id == id)
					{
						active_config_id.clear();
						active_config_name.clear();
					}
					cache.erase(std::remove_if(cache.begin(), cache.end(),
						[&](const entry_t& item) { return item.id == id; }), cache.end());
				}
				return post_mutation([id]()
				{
					std::string err;
					if (!cloud_configs::remove(id, &err))
					{
						set_error(err);
						request_refresh_async();
						return;
					}
					invalidate();
					request_refresh_async();
				});
			}

			inline auto rename_config(const std::string& old_name, const std::string& new_name) -> bool
			{
				if (new_name.empty() || old_name == new_name) return false;
				auto idx = peek_index();
				auto e = find_by_name(idx, old_name);
				if (!e || e->marketplace || find_by_name(idx, new_name)) return false;
				const std::string id = e->id;
				const bool autoload = e->autoload;
				const bool favorite = e->favorite;
				{
					std::lock_guard<std::mutex> lk(cache_mu);
					if (active_config_id == id) active_config_name = new_name;
					for (auto& item : cache)
						if (item.id == id) item.name = new_name;
				}
				return post_mutation([id, new_name, autoload, favorite]()
				{
					std::string err;
					if (!cloud_configs::update_meta(id, new_name, autoload, favorite, &err))
					{
						set_error(err);
						request_refresh_async();
						return;
					}
					invalidate();
					request_refresh_async();
				});
			}

			inline auto set_favorite(const std::string& name, bool fav) -> bool
			{
				auto idx = peek_index();
				auto e = find_by_name(idx, name);
				if (!e || e->marketplace) return false;
				const std::string id = e->id;
				const std::string title = e->name;
				const bool autoload = e->autoload;
				{
					std::lock_guard<std::mutex> lk(cache_mu);
					for (auto& item : cache)
						if (item.id == id) item.favorite = fav;
				}
				return post_mutation([id, title, autoload, fav]()
				{
					std::string err;
					if (!cloud_configs::update_meta(id, title, autoload, fav, &err))
					{
						set_error(err);
						request_refresh_async();
						return;
					}
					invalidate();
					request_refresh_async();
				});
			}

			inline auto set_autoload(const std::string& name, bool on) -> bool
			{
				auto idx = peek_index();
				auto e = find_by_name(idx, name);
				if (!e || e->marketplace) return false;
				const std::string id = e->id;
				const std::string title = e->name;
				const bool favorite = e->favorite;
				{
					std::lock_guard<std::mutex> lk(cache_mu);
					for (auto& item : cache)
					{
						if (item.id == id) item.autoload = on;
						else if (on && !item.marketplace) item.autoload = false;
					}
				}
				return post_mutation([id, title, on, favorite]()
				{
					std::string err;
					if (!cloud_configs::update_meta(id, title, on, favorite, &err))
					{
						set_error(err);
						request_refresh_async();
						return;
					}
					invalidate();
					request_refresh_async();
				});
			}

			inline auto set_keybind(const std::string& name, int key) -> bool
			{
				std::lock_guard<std::mutex> lk(cache_mu);
				profile_keybinds[name] = key;
				for (auto& item : cache)
					if (item.name == name) item.keybind = key;
				return true;
			}

			inline auto get_autoload_name() -> std::string
			{
				auto idx = peek_index();
				for (const auto& e : idx)
					if (!e.marketplace && e.autoload) return e.name;
				// Server lists owned configs newest-first (updated_at DESC);
				// fall back to the most recently updated owned profile.
				for (const auto& e : idx)
					if (!e.marketplace) return e.name;
				return {};
			}

			// Runs off the overlay thread: fetches the cloud list and target
			// body over HTTPS, then hands it to tick_autosave() so
			// deserialize_cloud() always mutates cfg->options/locations on the
			// overlay thread with zero data races. A transient cloud failure is
			// retried instead of disabling autoload/autosave for the session.
			inline DWORD WINAPI autoload_main(LPVOID)
			{
				for (;;)
				{
					if (stopping.load(std::memory_order_acquire)) return 0;
					if (refresh(true))
					{
						auto name = get_autoload_name();
						cloud_configs::Entry fetched{};
						bool has_entry = false;
						bool ok = true;
						if (!name.empty())
						{
							if (!lookup_entry(name, &fetched)) ok = false;
							else has_entry = true;
						}
						if (ok)
						{
							{
								std::lock_guard<std::mutex> lk(cache_mu);
								pending_autoload_has_entry = has_entry;
								pending_autoload_entry = std::move(fetched);
							}
							autoload_fetched.store(true, std::memory_order_release);
							return 0;
						}
					}
					for (int i = 0; i < 30; ++i)
					{
						if (stopping.load(std::memory_order_acquire)) return 0;
						Sleep(100);
					}
				}
			}

			inline auto autoload_if_set() -> bool
			{
				if (autoload_started.exchange(true, std::memory_order_acq_rel)) return false;
				HANDLE thread = CreateThread(nullptr, 0, autoload_main, nullptr, 0, nullptr);
				if (!thread)
				{
					autoload_started.store(false, std::memory_order_release);
					return false;
				}
				{
					std::lock_guard<std::mutex> lk(cache_mu);
					autoload_thread = thread;
				}
				return true;
			}

			// Debounced cloud autosave called from the overlay thread. Also
			// applies the fetched startup profile on the overlay thread so
			// cfg->options and locations are never mutated cross-thread.
			inline auto tick_autosave(bool menu_closed_now) -> void
			{
				if (stopping.load(std::memory_order_acquire)) return;
				if (menu_closed_now)
					final_save_pending.store(true, std::memory_order_release);

				if (autoload_fetched.exchange(false, std::memory_order_acq_rel))
				{
					if (autoload_ready.load(std::memory_order_acquire)) return;
					bool has_entry = false;
					cloud_configs::Entry pending{};
					{
						std::lock_guard<std::mutex> lk(cache_mu);
						has_entry = pending_autoload_has_entry;
						pending_autoload_has_entry = false;
						if (has_entry) pending = std::move(pending_autoload_entry);
					}
					if (has_entry)
					{
						if (deserialize_apply(pending.body, pending.marketplace))
						{
							const std::string resolved_name = pending.title.empty() ? pending.id : pending.title;
							const std::string snapshot = serialize_current();
							if (!pending.marketplace)
							{
								{
									std::lock_guard<std::mutex> lk(cache_mu);
									active_config_id = pending.id;
									active_config_name = resolved_name;
									last_saved_body = snapshot;
								}
								if (!pending.autoload && !pending.id.empty())
									set_autoload(resolved_name, true);
							}
							autoload_ready.store(true, std::memory_order_release);
						}
						else
						{
							// A broken autoload document must not disable cloud
							// autosave for the whole session.
							const std::string baseline = serialize_current();
							{
								std::lock_guard<std::mutex> lk(cache_mu);
								last_saved_body = baseline;
							}
							autoload_ready.store(true, std::memory_order_release);
						}
					}
					else
					{
						const std::string baseline = serialize_current();
						{
							std::lock_guard<std::mutex> lk(cache_mu);
							last_saved_body = baseline;
						}
						autoload_ready.store(true, std::memory_order_release);
					}
					return;
				}

				if (!autoload_ready.load(std::memory_order_acquire)) return;
				if (autosave_in_flight.load(std::memory_order_acquire)) return;
				if (!cloud_configs::available()) return;

				constexpr uint64_t kAutosaveCooldownMs = 35000;
				constexpr uint64_t kPollIntervalMs     = 5000;
				const uint64_t now_ms = (uint64_t)GetTickCount64();
				const bool force = final_save_pending.exchange(false, std::memory_order_acq_rel);

				if (!force && last_autosave_ms != 0 && (now_ms - last_autosave_ms) < kAutosaveCooldownMs)
					return;
				if (!force && !menu_closed_now && last_autosave_check_ms != 0 &&
					(now_ms - last_autosave_check_ms) < kPollIntervalMs)
					return;
				last_autosave_check_ms = now_ms;

				const std::string body = serialize_current();
				cloud_configs::Entry in;
				{
					std::lock_guard<std::mutex> lk(cache_mu);
					if (body == last_saved_body) return;

					const entry_t* target = nullptr;
					if (!active_config_id.empty())
					{
						for (const auto& item : cache)
						{
							if (!item.marketplace && item.id == active_config_id)
							{
								target = &item;
								break;
							}
						}
					}
					if (!target)
					{
						for (const auto& item : cache)
						{
							if (!item.marketplace && item.name == "Default")
							{
								target = &item;
								break;
							}
						}
					}
					if (target)
					{
						in.id = target->id;
						in.title = target->name;
						in.favorite = target->favorite;
						in.description = target->description;
						in.visibility = target->visibility;
					}
					else
					{
						in.title = "Default";
					}
					if (in.visibility.empty()) in.visibility = "private";
					in.autoload = true;
					in.body = body;
				}

				bool expected = false;
				if (!autosave_in_flight.compare_exchange_strong(expected, true)) return;
				last_autosave_ms = now_ms;

				const bool queued = post_mutation([in]()
				{
					struct FlightReset {
						~FlightReset() { autosave_in_flight.store(false, std::memory_order_release); }
					} reset_guard;

					cloud_configs::Entry saved;
					std::string err;
					if (!cloud_configs::save(in, &saved, &err))
					{
						set_error(err);
						return;
					}
					saved.marketplace = false;
					saved.autoload = true;
					entry_t cached = to_entry(saved);
					{
						std::lock_guard<std::mutex> lk(cache_mu);
						auto kb = profile_keybinds.find(cached.name);
						if (kb != profile_keybinds.end()) cached.keybind = kb->second;
						for (auto& item : cache)
							if (!item.marketplace) item.autoload = false;
						active_config_id = cached.id;
						active_config_name = cached.name;
						last_saved_body = in.body;
					}
					autoload_ready.store(true, std::memory_order_release);
					upsert_cached_entry(cached);
					clear_error();
				});
				if (!queued)
				{
					autosave_in_flight.store(false, std::memory_order_release);
					final_save_pending.store(true, std::memory_order_release);
				}
			}

			inline auto clipboard_set(const std::string& text) -> bool
			{
				if (!OpenClipboard(nullptr)) return false;
				EmptyClipboard();
				HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
				if (!h) { CloseClipboard(); return false; }
				char* p = (char*)GlobalLock(h);
				std::memcpy(p, text.c_str(), text.size() + 1);
				GlobalUnlock(h);
				SetClipboardData(CF_TEXT, h);
				CloseClipboard();
				return true;
			}

			inline auto clipboard_get() -> std::string
			{
				if (!OpenClipboard(nullptr)) return {};
				HANDLE h = GetClipboardData(CF_TEXT);
				if (!h) { CloseClipboard(); return {}; }
				const char* p = (const char*)GlobalLock(h);
				std::string s = p ? p : "";
				GlobalUnlock(h);
				CloseClipboard();
				return s;
			}

			inline auto export_to_clipboard(const std::string& name) -> bool
			{
				auto idx = peek_index();
				auto e = find_by_name(idx, name);
				if (!e) return false;
				if (!e->share_code.empty()) return clipboard_set(e->share_code);
				cloud_configs::Entry ce;
				if (!lookup_entry(name, &ce)) return false;
				return !ce.share_code.empty() && clipboard_set(ce.share_code);
			}

			inline auto import_share_code(const std::string& code) -> bool;

			inline auto import_from_clipboard(const std::string& name) -> bool
			{
				(void)name;
				const std::string code = clipboard_get();
				if (code.empty()) return false;
				return import_share_code(code);
			}

			inline auto import_share_code(const std::string& code) -> bool
			{
				if (code.empty()) return false;
				const bool keep = keep_binds;
				return post_mutation([code, keep]()
				{
					std::string err;
					if (!cloud_configs::import_share(code, keep, &err))
					{
						set_error(err);
						return;
					}
					invalidate();
					request_refresh_async();
				});
			}
		}


		namespace ui
		{
			inline char        search_buf[64]   = {};
			inline char        new_name_buf[64] = {};
			inline char        rename_buf[64]   = {};
			inline char        share_buf[32]    = {};
			inline std::string selected;
			inline bool        renaming = false;
			inline std::unordered_map<std::string, float> row_hover;

			inline auto matches(const std::string& s) -> bool
			{
				if (search_buf[0] == '\0') return true;
				std::string a = s, b = search_buf;
				std::transform(a.begin(), a.end(), a.begin(), [](unsigned char c){ return (char)std::tolower(c); });
				std::transform(b.begin(), b.end(), b.begin(), [](unsigned char c){ return (char)std::tolower(c); });
				return a.find(b) != std::string::npos;
			}

			inline auto format_time(uint64_t epoch, bool with_year) -> std::string
			{
				if (epoch == 0) return "never";
				std::time_t t = (std::time_t)epoch;
				std::tm tm{};
				localtime_s(&tm, &t);
				char buf[48];
				std::strftime(buf, sizeof buf, with_year ? "%d %b %Y, %H:%M" : "%d %b, %H:%M", &tm);
				return buf;
			}

			inline auto initial_of(const std::string& s) -> char
			{
				for (unsigned char c : s) if (std::isalnum(c)) return (char)std::toupper(c);
				return '#';
			}

			inline auto empty_state(const char* text) -> void
			{
				ImFont* fnt = font->get(ui_font_data, 13);
				if (!fnt) return;
				const ImVec2 cur = ImGui::GetCursorScreenPos();
				const float  w   = ImGui::GetContentRegionAvail().x;
				const float  h   = ImGui::GetContentRegionAvail().y;
				const ImVec2 ts  = fnt->CalcTextSizeA(fnt->FontSize, FLT_MAX, 0.f, text);
				gui->window_drawlist()->AddText(fnt, fnt->FontSize, ImVec2(IM_FLOOR(cur.x + (w - ts.x) * 0.5f), IM_FLOOR(cur.y + ImMax(0.f, h * 0.5f - ts.y))), draw->get_clr(clr->widgets.text_inactive, 0.8f), text);
			}

			inline auto tile(ImDrawList* dl, ImVec2 tl, float size, const std::string& name, ImVec4 col, float emphasis) -> void
			{
				ImFont* f = font->get(ui_font_bold_data, size > SCALE(30.f) ? 15 : 12);
				dl->AddRectFilled(tl, ImVec2(tl.x + size, tl.y + size), draw->get_clr(col, 0.16f + 0.10f * emphasis), SCALE(7.f));
				dl->AddRect(tl, ImVec2(tl.x + size, tl.y + size), draw->get_clr(col, 0.30f + 0.35f * emphasis), SCALE(7.f), 0, SCALE(1.f));
				if (f)
				{
					const char s[2] = { initial_of(name), 0 };
					const ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.f, s);
					dl->AddText(f, f->FontSize, ImVec2(IM_FLOOR(tl.x + (size - ts.x) * 0.5f), IM_FLOOR(tl.y + (size - ts.y) * 0.5f)), draw->get_clr(col), s);
				}
			}

			inline auto mini_chip(ImDrawList* dl, float& right, float cy, const char* text, ImVec4 col) -> void
			{
				ImFont* f = font->get(ui_font_bold_data, 10);
				if (!f) return;
				const float w = ::ui::chip(dl, f, right, cy, text, draw->get_clr(col, 0.16f), draw->get_clr(col, 0.45f), draw->get_clr(col), SCALE(7.f), SCALE(18.f), SCALE(5.f));
				right -= w + SCALE(6.f);
			}

			struct btn_anim_t { float hover{ 0.f }; float press{ 0.f }; };

			inline auto wide_button(const char* id, ::ui::icon ic, const char* label, ImVec4 accent, float w, bool danger = false) -> bool
			{
				ImFont* fnt = font->get(ui_font_bold_data, 12);
				const float  h   = SCALE(34.f);
				const ImVec2 cur = ImGui::GetCursorScreenPos();
				const ImRect r{ cur, ImVec2(cur.x + w, cur.y + h) };

				ImGui::PushID(id);
				ImGui::InvisibleButton("##wb", ImVec2(w, h));
				const bool hovered = ImGui::IsItemHovered();
				const bool held    = ImGui::IsItemActive();
				const bool clicked = ImGui::IsItemClicked();
				auto a = gui->anim_container<btn_anim_t>(ImGui::GetItemID());
				ImGui::PopID();

				gui->easing(a->hover, hovered ? 1.f : 0.f, 10.f, static_easing);
				gui->easing(a->press, held    ? 1.f : 0.f, 18.f, dynamic_easing);

				ImDrawList* dl = gui->window_drawlist();
				const float rr = SCALE(8.f);
				dl->AddRectFilled(r.Min, r.Max, draw->get_clr(clr->widgets.background), rr);
				if (a->hover > 0.01f) dl->AddRectFilled(r.Min, r.Max, draw->get_clr(clr->widgets.sub_background, a->hover), rr);
				if (a->press > 0.01f) dl->AddRectFilled(r.Min, r.Max, draw->get_clr(accent, 0.14f * a->press), rr);
				dl->AddRect(r.Min, r.Max, draw->get_clr(danger ? accent : ImVec4(clr->widgets.stroke.Value), danger ? 0.35f + 0.4f * a->hover : 0.6f + 0.4f * a->hover), rr, 0, SCALE(1.f));

				const ImVec2 ic_c(r.Min.x + SCALE(16.f), r.GetCenter().y);
				::ui::icon_draw(dl, ic, ic_c, SCALE(13.f), draw->get_clr(accent, 0.75f + 0.25f * a->hover), SCALE(1.4f));
				if (fnt)
					draw->text_clipped(dl, fnt, ImVec2(ic_c.x + SCALE(14.f), r.Min.y), ImVec2(r.Max.x - SCALE(8.f), r.Max.y), draw->get_clr(hovered ? clr->widgets.text : clr->widgets.text_inactive), label, NULL, NULL, ImVec2(0.f, 0.5f));
				return clicked;
			}

			inline auto toggle_chip(const char* id, const char* label, bool on, ImVec4 col) -> bool
			{
				ImFont* f = font->get(ui_font_bold_data, 10);
				if (!f) return false;
				const ImVec2 ts  = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.f, label);
				const float  w   = ts.x + SCALE(22.f);
				const float  h   = SCALE(22.f);
				const ImVec2 cur = ImGui::GetCursorScreenPos();
				ImGui::PushID(id);
				ImGui::InvisibleButton("##tc", ImVec2(w, h));
				const bool hovered = ImGui::IsItemHovered();
				const bool clicked = ImGui::IsItemClicked();
				ImGui::PopID();
				ImDrawList* dl = gui->window_drawlist();
				const ImVec4 c = on ? col : ImVec4(clr->widgets.text_inactive.Value);
				dl->AddRectFilled(cur, ImVec2(cur.x + w, cur.y + h), draw->get_clr(c, on ? 0.18f : (hovered ? 0.10f : 0.06f)), h * 0.5f);
				dl->AddRect(cur, ImVec2(cur.x + w, cur.y + h), draw->get_clr(c, on ? 0.55f : 0.25f), h * 0.5f, 0, SCALE(1.f));
				dl->AddText(f, f->FontSize, ImVec2(IM_FLOOR(cur.x + SCALE(11.f)), IM_FLOOR(cur.y + (h - ts.y) * 0.5f)), draw->get_clr(c, on ? 1.f : 0.8f), label);
				return clicked;
			}

			inline auto render_left() -> void
			{
				ImFont* fnt    = font->get(ui_font_bold_data, 13);
				ImFont* fnt_sm = font->get(ui_font_data, 11);
				if (!fnt || !fnt_sm) return;

				const float panel_w = ImGui::GetContentRegionAvail().x;

				widgets->list_search_field("Search profile", search_buf, sizeof search_buf, panel_w);

				auto idx = backend::load_index();
				std::vector<const backend::entry_t*> rows;
				for (const auto& e : idx) if (matches(e.name)) rows.push_back(&e);
				std::stable_sort(rows.begin(), rows.end(), [](const backend::entry_t* a, const backend::entry_t* b) {
					if (a->favorite != b->favorite) return a->favorite;
					return a->modified > b->modified;
				});

				{
					ImFont* fc = font->get(ui_font_bold_data, 10);
					const ImVec2 cur = ImGui::GetCursorScreenPos();
					const float  h   = SCALE(20.f);
					if (fc)
					{
						char buf[48];
						snprintf(buf, sizeof buf, "%zu PROFILE%s", idx.size(), idx.size() == 1 ? "" : "S");
						gui->window_drawlist()->AddText(fc, fc->FontSize, ImVec2(IM_FLOOR(cur.x + SCALE(4.f)), IM_FLOOR(cur.y + (h - fc->FontSize) * 0.5f)), draw->get_clr(clr->widgets.text_inactive, 0.85f), buf);
						const char* hint = "star = favorite";
						const ImVec2 hs = fc->CalcTextSizeA(fc->FontSize, FLT_MAX, 0.f, hint);
						gui->window_drawlist()->AddText(fc, fc->FontSize, ImVec2(IM_FLOOR(cur.x + panel_w - hs.x - SCALE(4.f)), IM_FLOOR(cur.y + (h - fc->FontSize) * 0.5f)), draw->get_clr(clr->widgets.text_inactive, 0.55f), hint);
					}
					ImGui::Dummy(ImVec2(panel_w, h));
				}

				const std::string cfg_error = backend::get_error();
				if (!cfg_error.empty())
				{
					ImFont* fe = font->get(ui_font_data, 10);
					if (fe)
					{
						const ImVec2 cur = ImGui::GetCursorScreenPos();
						draw->text_clipped(gui->window_drawlist(), fe, cur,
							ImVec2(cur.x + panel_w, cur.y + SCALE(16.f)),
							draw->get_clr(ImVec4(1.f, 0.42f, 0.42f, 1.f)),
							cfg_error.c_str(), gui->text_end(cfg_error.c_str()), NULL, ImVec2(0.f, 0.5f));
					}
					ImGui::Dummy(ImVec2(panel_w, SCALE(18.f)));
				}

				ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize,     SCALE(4.f));
				ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarRounding, SCALE(2.f));
				ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,     ImVec2(0.f, SCALE(4.f)));
				ImGui::PushStyleColor(ImGuiCol_ScrollbarBg,          IM_COL32(0, 0, 0, 0));
				ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab,        draw->get_clr(clr->widgets.sub_stroke));
				ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, draw->get_clr(clr->widgets.stroke));
				ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive,  draw->get_clr(clr->accent));
				ImGui::PushStyleColor(ImGuiCol_ChildBg,              IM_COL32(0, 0, 0, 0));

				const float scroll_h = ImGui::GetContentRegionAvail().y;
				if (var->gui.reset_scroll) ImGui::SetNextWindowScroll(ImVec2(-1.f, 0.f));
				ImGui::BeginChild("##cfg_scroll", ImVec2(panel_w, scroll_h), false, ImGuiWindowFlags_NoMove);

				const float row_h   = SCALE(46.f);
				const float row_gap = SCALE(3.f);
				const float pad_x   = SCALE(6.f);
				const float tile_s  = SCALE(28.f);
				const bool  has_sb  = rows.size() * (row_h + row_gap) > scroll_h;
				const float sb_gap  = has_sb ? SCALE(10.f) : 0.f;

				for (auto it = row_hover.begin(); it != row_hover.end(); )
				{
					bool alive = false;
					for (const auto e : rows) if (e->name == it->first) { alive = true; break; }
					it = alive ? std::next(it) : row_hover.erase(it);
				}

				for (size_t i = 0; i < rows.size(); ++i)
				{
					const auto& e = *rows[i];
					const float row_w = ImGui::GetContentRegionAvail().x - sb_gap;
					const ImVec2 cur  = ImGui::GetCursorScreenPos();
					const ImRect rr{ cur, ImVec2(cur.x + row_w, cur.y + row_h) };

					const float  star_s = SCALE(26.f);
					const ImRect star_r{ ImVec2(rr.Max.x - pad_x - star_s, rr.GetCenter().y - star_s * 0.5f), ImVec2(rr.Max.x - pad_x, rr.GetCenter().y + star_s * 0.5f) };

					ImGui::PushID((int)i);
					ImGui::InvisibleButton("##row", ImVec2(row_w, row_h));
					const bool hovered  = ImGui::IsItemHovered();
					const bool clicked  = ImGui::IsItemClicked();
					ImGui::PopID();
					const bool star_hov = !e.marketplace && hovered && ImGui::IsMouseHoveringRect(star_r.Min, star_r.Max, false);

					const bool sel = selected == e.name;
					if (clicked)
					{
						if (star_hov) backend::set_favorite(e.name, !e.favorite);
						else          { selected = sel ? std::string{} : e.name; renaming = false; }
					}

					float& hv = row_hover[e.name];
					gui->easing(hv, (hovered || sel) ? 1.f : 0.f, 12.f, static_easing);

					ImDrawList* dl = gui->window_drawlist();
					const float rad = SCALE(8.f);
					if (sel)
					{
						dl->AddRectFilled(rr.Min, rr.Max, draw->get_clr(clr->widgets.sub_background), rad);
						dl->AddRect(rr.Min, rr.Max, draw->get_clr(clr->accent, 0.65f), rad, 0, SCALE(1.f));
					}
					else if (hv > 0.01f)
					{
						dl->AddRectFilled(rr.Min, rr.Max, draw->get_clr(clr->widgets.sub_background, 0.7f * hv), rad);
					}

					const ImVec4 tcol = e.favorite ? ImVec4(1.f, 0.78f, 0.25f, 1.f) : clr->accent.Value;
					tile(dl, ImVec2(rr.Min.x + pad_x + SCALE(2.f), rr.GetCenter().y - tile_s * 0.5f), tile_s, e.name, tcol, hv);

					float tag_right = rr.Max.x - pad_x - SCALE(4.f);
					if (!e.marketplace)
					{
						const ImU32 star_col = e.favorite ? draw->get_clr(ImVec4(1.f, 0.78f, 0.25f, 1.f)) : draw->get_clr(clr->widgets.text_inactive, star_hov ? 0.9f : 0.35f + 0.25f * hv);
						::ui::icon_draw(dl, ::ui::icon::star, star_r.GetCenter(), SCALE(14.f), star_col, SCALE(1.4f));
						tag_right = star_r.Min.x - SCALE(8.f);
					}
					if (e.update_available) mini_chip(dl, tag_right, rr.GetCenter().y, "UPDATE", ImVec4(0.35f, 0.82f, 1.f, 1.f));
					if (e.marketplace) mini_chip(dl, tag_right, rr.GetCenter().y, "SUB", ImVec4(0.75f, 0.65f, 1.f, 1.f));
					if (e.autoload) mini_chip(dl, tag_right, rr.GetCenter().y, "AUTO", clr->accent.Value);
					if (e.keybind > 0) mini_chip(dl, tag_right, rr.GetCenter().y, "BIND", ImVec4(0.45f, 0.90f, 0.60f, 1.f));

					const float tx  = rr.Min.x + pad_x + SCALE(2.f) + tile_s + SCALE(10.f);
					const float txr = tag_right - SCALE(4.f);
					draw->text_clipped(dl, fnt, ImVec2(tx, rr.Min.y + SCALE(6.f)), ImVec2(txr, rr.Min.y + SCALE(6.f) + fnt->FontSize + SCALE(2.f)),
						draw->get_clr((sel || hv > 0.5f) ? clr->widgets.text : clr->widgets.text_inactive, 0.85f + 0.15f * hv),
						e.name.c_str(), gui->text_end(e.name.c_str()), NULL, ImVec2(0.f, 0.5f));
					const std::string sub = format_time(e.modified, false);
					dl->AddText(fnt_sm, fnt_sm->FontSize, ImVec2(IM_FLOOR(tx), IM_FLOOR(rr.Max.y - SCALE(7.f) - fnt_sm->FontSize)), draw->get_clr(clr->widgets.text_inactive, 0.7f), sub.c_str());

					ImGui::Dummy(ImVec2(0.f, row_gap));
				}

				if (rows.empty())
					empty_state(idx.empty() ? "No profiles yet" : "No match");

				ImGui::EndChild();
				ImGui::PopStyleColor(5);
				ImGui::PopStyleVar(3);
			}

			inline auto render_new_profile(float panel_w) -> void
			{
				ImFont* f_lbl = font->get(ui_font_bold_data, 10);
				if (f_lbl)
				{
					const ImVec2 cur = ImGui::GetCursorScreenPos();
					gui->window_drawlist()->AddText(f_lbl, f_lbl->FontSize, ImVec2(IM_FLOOR(cur.x + SCALE(4.f)), IM_FLOOR(cur.y + SCALE(4.f))), draw->get_clr(clr->widgets.text_inactive, 0.85f), "NEW PROFILE");
					ImGui::Dummy(ImVec2(panel_w, SCALE(20.f)));
				}

				widgets->input_field("Profile name##cfg_new", new_name_buf, (int)sizeof new_name_buf);
				ImGui::Dummy(ImVec2(0.f, SCALE(6.f)));

				const float gap  = SCALE(8.f);
				const float half = IM_FLOOR((panel_w - gap) * 0.5f);
				if (wide_button("cfg_create", ::ui::icon::plus, "Create", clr->accent.Value, half))
				{
					if (new_name_buf[0] != '\0')
					{
						std::string n = new_name_buf;
						if (backend::save_config(n)) { selected = n; new_name_buf[0] = '\0'; }
					}
				}
				ImGui::SameLine(0.f, gap);
				if (wide_button("cfg_import", ::ui::icon::download, "Import clipboard", clr->accent.Value, half))
				{
					if (new_name_buf[0] != '\0')
					{
						std::string n = new_name_buf;
						if (backend::import_from_clipboard(n)) { selected = n; new_name_buf[0] = '\0'; }
					}
				}

				ImGui::Dummy(ImVec2(0.f, SCALE(6.f)));
				widgets->input_field("TCFG share code##cfg_share", share_buf, (int)sizeof share_buf);
				ImGui::Dummy(ImVec2(0.f, SCALE(6.f)));
				if (wide_button("cfg_share_import", ::ui::icon::download, "Import share code", clr->accent.Value, panel_w))
				{
					if (share_buf[0] != '\0' && backend::import_share_code(share_buf))
						share_buf[0] = '\0';
				}
			}

			inline auto render_right() -> void
			{
				const float panel_w = ImGui::GetContentRegionAvail().x;

				auto idx = backend::load_index();
				backend::entry_t* e = selected.empty() ? nullptr : backend::find_by_name(idx, selected);

				if (!e)
				{
					render_new_profile(panel_w);
					ImGui::Dummy(ImVec2(0.f, SCALE(16.f)));
					empty_state("Select a profile to manage it");
					return;
				}

				ImFont* f_name = font->get(ui_font_bold_data, 16);
				ImFont* f_sub  = font->get(ui_font_data, 12);
				if (!f_name || !f_sub) return;

				{
					ImDrawList* dl  = gui->window_drawlist();
					const ImVec2 cur = ImGui::GetCursorScreenPos();
					const float  h   = SCALE(54.f);
					const float  ts  = SCALE(36.f);
					const ImVec4 tcol = e->favorite ? ImVec4(1.f, 0.78f, 0.25f, 1.f) : clr->accent.Value;
					tile(dl, ImVec2(cur.x + SCALE(4.f), cur.y + (h - ts) * 0.5f), ts, e->name, tcol, 1.f);

					const float tx = cur.x + SCALE(4.f) + ts + SCALE(12.f);
					draw->text_clipped(dl, f_name, ImVec2(tx, cur.y + SCALE(6.f)), ImVec2(cur.x + panel_w, cur.y + SCALE(6.f) + f_name->FontSize + SCALE(4.f)),
						draw->get_clr(clr->widgets.text), e->name.c_str(), gui->text_end(e->name.c_str()), NULL, ImVec2(0.f, 0.5f));
					const std::string sub = "Saved " + format_time(e->modified, true);
					dl->AddText(f_sub, f_sub->FontSize, ImVec2(IM_FLOOR(tx), IM_FLOOR(cur.y + h - SCALE(8.f) - f_sub->FontSize)), draw->get_clr(clr->widgets.text_inactive), sub.c_str());

					ImGui::Dummy(ImVec2(panel_w, h));
				}

				{
					const ImVec2 c0 = ImGui::GetCursorScreenPos();
					if (!e->marketplace)
					{
						if (toggle_chip("cfg_fav", "FAVORITE", e->favorite, ImVec4(1.f, 0.78f, 0.25f, 1.f)))
							backend::set_favorite(e->name, !e->favorite);
						ImGui::SameLine(0.f, SCALE(6.f));
						if (toggle_chip("cfg_auto", "AUTO LOAD", e->autoload, clr->accent.Value))
							backend::set_autoload(e->name, !e->autoload);
						ImGui::SameLine(0.f, SCALE(6.f));
					}
					if (toggle_chip("cfg_keepbinds", "KEEP MY KEYBINDS", backend::keep_binds, clr->accent.Value))
						backend::keep_binds = !backend::keep_binds;
					(void)c0;
				}

				ImGui::Dummy(ImVec2(0.f, SCALE(10.f)));
				{
					ImDrawList* dl = gui->window_drawlist();
					const ImVec2 cur = ImGui::GetCursorScreenPos();
					const float ly = IM_FLOOR(cur.y) + 0.5f;
					dl->AddLine(ImVec2(cur.x, ly), ImVec2(cur.x + panel_w, ly), ::ui::white(0.06f), 1.f);
					ImGui::Dummy(ImVec2(0.f, SCALE(10.f)));
				}

				{
					ImFont* f_lbl = font->get(ui_font_bold_data, 10);
					const ImVec2 cur = ImGui::GetCursorScreenPos();
					const float  h   = SCALE(28.f);
					if (f_lbl)
						gui->window_drawlist()->AddText(f_lbl, f_lbl->FontSize, ImVec2(IM_FLOOR(cur.x + SCALE(4.f)), IM_FLOOR(cur.y + (h - f_lbl->FontSize) * 0.5f)), draw->get_clr(clr->widgets.text_inactive, 0.85f), "QUICK LOAD KEY");

					static int         s_kb_key = 0;
					static std::string s_kb_for;
					if (s_kb_for != selected) { s_kb_key = e->keybind; s_kb_for = selected; }

					ImGui::SetCursorScreenPos(ImVec2(cur.x + panel_w - SCALE(110.f), cur.y));
					const int prev = s_kb_key;
					widgets->key_select("##cfg_ql_bind", &s_kb_key);
					if (s_kb_key != prev) backend::set_keybind(e->name, s_kb_key);
					ImGui::SetCursorScreenPos(ImVec2(cur.x, cur.y + h));
				}

				ImGui::Dummy(ImVec2(0.f, SCALE(10.f)));

				const float gap  = SCALE(8.f);
				const float half = IM_FLOOR((panel_w - gap) * 0.5f);

				if (wide_button("cfg_load", ::ui::icon::download, "Load", clr->accent.Value, half))
				{
					backend::load_config(e->name);
				}
				ImGui::SameLine(0.f, gap);
				if (wide_button("cfg_save", ::ui::icon::check, e->marketplace ? "Save as copy" : "Save changes", clr->accent.Value, half))
				{
					backend::save_config(e->name);
				}
				ImGui::Dummy(ImVec2(0.f, gap));

				if (e->marketplace && e->update_available)
				{
					if (wide_button("cfg_sync", ::ui::icon::activity, "Sync upstream update", ImVec4(0.35f, 0.82f, 1.f, 1.f), panel_w))
					{
						backend::sync_config(e->name);
					}
					ImGui::Dummy(ImVec2(0.f, gap));
				}

				if (e->marketplace)
				{
					if (wide_button("cfg_export", ::ui::icon::copy, "Export", clr->accent.Value, panel_w))
					{
						backend::export_to_clipboard(e->name);
					}
				}
				else
				{
					if (wide_button("cfg_export", ::ui::icon::copy, "Export", clr->accent.Value, half))
					{
						backend::export_to_clipboard(e->name);
					}
					ImGui::SameLine(0.f, gap);
					if (wide_button("cfg_rename", ::ui::icon::type, renaming ? "Cancel rename" : "Rename", clr->accent.Value, half))
					{
						renaming = !renaming;
						if (renaming) std::snprintf(rename_buf, sizeof rename_buf, "%s", e->name.c_str());
					}
				}
				ImGui::Dummy(ImVec2(0.f, gap));

				if (!e->marketplace && renaming)
				{
					widgets->input_field("New name##cfg_rename_in", rename_buf, (int)sizeof rename_buf);
					ImGui::Dummy(ImVec2(0.f, SCALE(6.f)));
					if (wide_button("cfg_rename_apply", ::ui::icon::check, "Apply new name", clr->accent.Value, panel_w))
					{
						std::string nn = rename_buf;
						if (!nn.empty() && backend::rename_config(e->name, nn)) selected = nn;
						renaming = false; rename_buf[0] = '\0';
					}
					ImGui::Dummy(ImVec2(0.f, gap));
				}

				if (wide_button("cfg_delete", ::ui::icon::ban, e->marketplace ? "Unsubscribe" : "Delete profile", ImVec4(0.95f, 0.36f, 0.36f, 1.f), panel_w, true))
				{
					backend::delete_config(e->name);
					selected.clear(); renaming = false;
					return;
				}

				ImGui::Dummy(ImVec2(0.f, SCALE(14.f)));
				render_new_profile(panel_w);
			}

			inline auto render_panels() -> void
			{
				{
					static double s_last_fired = -1.0;
					const  double now = ImGui::GetTime();
					if (now - s_last_fired > 0.4)
					{
						auto kb_idx = backend::peek_index();
						for (const auto& ke : kb_idx)
						{
							if (ke.keybind > 0 && ke.keybind < 256 && (GetAsyncKeyState(ke.keybind) & 0x8000))
							{
								if (backend::load_config(ke.name))
									s_last_fired = now;
								break;
							}
						}
					}
				}

				gui->begin_group();
				widgets->begin_child("configs_left");
				render_left();
				widgets->end_child();
				gui->end_group();

				gui->sameline(0.f, SCALE(elements->content.spacing.x));

				gui->begin_group();
				widgets->begin_child("configs_right");
				render_right();
				widgets->end_child();
				gui->end_group();
			}
		}

		inline auto render_panels() -> void { ui::render_panels(); }
	}
}
