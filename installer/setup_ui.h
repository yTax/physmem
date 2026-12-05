#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdint>
#include <functional>
#include <string>

struct ID2D1Factory;
struct ID2D1HwndRenderTarget;
struct ID2D1RenderTarget;
struct IDWriteFactory;
struct IDWriteTextFormat;

namespace installer
{
	enum class UiView
	{
		kIdle,
		kFetch,
		kApprove,
		kInstall,
		kDone,
		kError,
	};

	enum class StageState
	{
		kPending,
		kActive,
		kDone,
	};

	enum class ErrorStage
	{
		kCode,
		kApprove,
		kInstall,
	};

	struct UiModel
	{
		UiView view = UiView::kIdle;

		// Header / environment metadata
		bool elevated = false;
		std::wstring version;

		// Idle view
		std::wstring rtss_dir;
		bool rtss_detected = false;
		bool clipboard_detected = false;
		bool code_valid = false;
		size_t code_len = 0;
		bool code_focused = false;
		std::wstring inline_hint;

		// Fetch / install progress views
		StageState stages[3] = { StageState::kPending, StageState::kPending, StageState::kPending };
		float progress_target = 0.0f;
		float progress_display = 0.0f;
		float shimmer_phase = 0.0f;
		std::wstring progress_detail;
		bool cancelling = false;

		// Browser approval view
		std::wstring approval_code;
		bool approval_has_url = false;
		uint64_t approval_start_ms = 0;
		uint64_t approval_copied_until_ms = 0;

		// Completion view
		bool rtss_started = false;
		std::wstring done_note;

		// Error view
		ErrorStage error_stage = ErrorStage::kInstall;
		std::wstring error_title;
		std::wstring error_detail;
		bool token_cached = false;
		bool can_retry = true;
	};

	struct UiCallbacks
	{
		std::function<void()> on_start;
		std::function<void()> on_paste;
		std::function<void()> on_browse;
		std::function<void()> on_cancel;
		std::function<void()> on_copy_code;
		std::function<void()> on_open_approval;
		std::function<void()> on_retry;
		std::function<void()> on_back_to_idle;
		std::function<void()> on_close;
		std::function<void()> on_minimize;
	};

	class SetupUi
	{
	public:
		static constexpr float kLogicalWidth = 468.0f;
		static constexpr float kLogicalHeight = 416.0f;

		SetupUi();
		~SetupUi();

		SetupUi(const SetupUi&) = delete;
		SetupUi& operator=(const SetupUi&) = delete;

		bool Initialize(HWND hwnd, UiCallbacks callbacks);
		void Shutdown();

		void SetModel(const UiModel& model);
		UiModel& Model() { return model_; }
		const UiModel& Model() const { return model_; }

		void AttachCodeEdit(HWND edit);
		void UpdateLayout();
		void Invalidate();
		void SetDpi(UINT dpi);
		UINT Dpi() const { return dpi_; }
		float Scale() const { return (float)dpi_ / 96.0f; }
		HFONT EditFont() const { return edit_font_; }
		HBRUSH EditBrush() const { return edit_brush_; }

		// Returns true when the animation/countdown timer should run.
		bool NeedsTimer() const;
		void Tick();

		void Paint();
		void PaintToTarget(ID2D1RenderTarget* rt, float width, float height, bool draw_code_text = false,
		                   const std::wstring& code_preview = L"");

		LRESULT HandleNcHitTest(POINT screen_pt) const;
		bool HandleMouseMove(POINT client_pt);
		void HandleMouseLeave();
		bool HandleLButtonDown(POINT client_pt);
		bool HandleLButtonUp(POINT client_pt);
		bool HandleSetCursor(HWND hwnd, UINT hit_test) const;
		bool HandleKeyDown(WPARAM vk);

	private:
		enum class ControlId
		{
			kNone,
			kMinimize,
			kClose,
			kPaste,
			kChangeDir,
			kPrimaryCta,
			kSecondaryLeft,
			kCancelRight,
			kApproveCancel,
		};

		struct HitRect
		{
			ControlId id = ControlId::kNone;
			float left = 0.0f;
			float top = 0.0f;
			float right = 0.0f;
			float bottom = 0.0f;
			bool enabled = true;
		};

		bool EnsureDeviceResources();
		void DiscardDeviceResources();
		bool CreateTextFormats();
		void RebuildEditFont();
		void RebuildHitRects();
		ControlId HitTest(float dip_x, float dip_y) const;
		void InvokeControl(ControlId id);
		void ApplyWindowChrome();

		HWND hwnd_ = nullptr;
		HWND code_edit_ = nullptr;
		UINT dpi_ = 96;
		bool win11_rounded_ = false;
		bool tracking_mouse_ = false;
		ControlId hovered_ = ControlId::kNone;
		ControlId pressed_ = ControlId::kNone;

		UiModel model_{};
		UiCallbacks callbacks_{};

		HitRect hits_[8] = {};
		size_t hit_count_ = 0;

		HFONT edit_font_ = nullptr;
		HBRUSH edit_brush_ = nullptr;

		ID2D1Factory* d2d_factory_ = nullptr;
		ID2D1HwndRenderTarget* rt_ = nullptr;
		IDWriteFactory* dwrite_factory_ = nullptr;

		IDWriteTextFormat* fmt_brand_ = nullptr;
		IDWriteTextFormat* fmt_pill_ = nullptr;
		IDWriteTextFormat* fmt_title_ = nullptr;
		IDWriteTextFormat* fmt_body_ = nullptr;
		IDWriteTextFormat* fmt_label_ = nullptr;
		IDWriteTextFormat* fmt_small_ = nullptr;
		IDWriteTextFormat* fmt_btn_ = nullptr;
		IDWriteTextFormat* fmt_cta_ = nullptr;
		IDWriteTextFormat* fmt_mono_ = nullptr;
		IDWriteTextFormat* fmt_mono_bold_ = nullptr;
		IDWriteTextFormat* fmt_code_hero_ = nullptr;
	};
}
