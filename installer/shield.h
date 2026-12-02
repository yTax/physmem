#pragma once

#include <string>

// Quiet window around the privileged plugin copy.
//
// Narrow and fully reversible. Background scanners that hold handles on new
// binaries are paused (start types untouched, so Windows restores them on its
// own schedule), the keyboard and mouse are held so a stray click cannot break
// the write, and a topmost black curtain covers the desktop for the copy. No
// monitor power state or DisplayPort link is touched.
namespace shield
{
	bool RtssRunning();
	bool CloseRtss(unsigned int timeout_ms = 5000);
	bool InstallRtssViaWinget(const std::wstring& target_dir, std::wstring* error);
	bool LaunchRtssDesktopUser(const std::wstring& rtss_exe);

	// Stops the background scanners that hold handles on freshly written files.
	// Returns a short human summary for the completion screen.
	std::wstring QuietScanners();

	// Holds input and shows the curtain. Pair Begin() with Restore() on every
	// path; Restore() is also called by the destructor if still active.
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
		void* curtain_ = nullptr;
		bool active_ = false;
	};
}
