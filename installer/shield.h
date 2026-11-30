#pragma once

#include <string>

// Quiet window around the privileged plugin copy.
//
// Narrow and fully reversible. Background scanners that hold handles on new
// binaries are paused (start types untouched, so Windows restores them on its
// own schedule), the keyboard and mouse are held so a stray click cannot break
// the write, and the panel is blanked for the copy only when it was already on.
// A short-lived child process watches this phase and restores both input and
// display if the installer crashes or is killed mid-write, then exits cleanly
// as soon as Restore() completes.
namespace shield
{
	bool RtssRunning();

	// Stops the background scanners that hold handles on freshly written files.
	// Returns a short human summary for the completion screen.
	std::wstring QuietScanners();

	// Spawns the scoped display/input watchdog, holds input, and blanks the
	// display (if on). Pair Begin() with Restore() on every path; Restore() is
	// also called by the destructor if still active.
	struct Session
	{
		Session() = default;
		~Session();
		Session(const Session&) = delete;
		Session& operator=(const Session&) = delete;

		bool Begin(std::wstring* error);
		void Restore();

		bool active() const { return active_; }

	private:
		void* input_thread_ = nullptr;
		void* events_ = nullptr;
		void* guard_done_ = nullptr;
		bool active_ = false;
		bool display_off_ = false;
		bool display_was_on_ = true;
	};

	// Child entry point: "--display-guard <pid>".
	int RunDisplayGuard(unsigned long parent_pid);
}
