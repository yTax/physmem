#pragma once

#include <string>

// Quiet window around the privileged plugin copy.
//
// Narrow and fully reversible. The background scanners that hold handles on new
// binaries are paused (start types untouched, so Windows restores them on its
// own schedule), the keyboard and mouse are held so a stray click cannot break
// the write, and the panel is blanked for the copy only. Everything is released
// before the sign-in code is displayed, so the customer is never asked to read a
// code off a dark screen.
namespace shield
{
	bool RtssRunning();

	// Stops the background scanners that hold handles on freshly written files.
	// Returns a short human summary for the completion screen.
	std::wstring QuietScanners();

	// Holds input, blanks the display, and wakes it again on Restore(). Pair the
	// two on every path; the constructor does nothing on its own.
	struct Session
	{
		bool Begin(std::wstring* error);
		void Restore();

		bool active() const { return active_; }

	private:
		void* input_thread_ = nullptr;
		// HANDLE[2]: index 0 = armed, index 1 = release. Heap-owned because the
		// guard thread keeps using it after Begin returns.
		void* events_ = nullptr;
		bool active_ = false;
		bool display_off_ = false;
	};

	// Detached child that wakes the display if this process dies mid-copy. It
	// only ever turns the panel on, so running it when nothing was blanked is
	// harmless. Call before Session::Begin.
	bool SpawnDisplayGuard();

	// Child entry point: "--display-guard <pid>".
	int RunDisplayGuard(unsigned long parent_pid);
}
