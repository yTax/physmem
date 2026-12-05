#include "setup_ui.h"

#include <d2d1.h>
#include <dwrite.h>
#include <dwrite_1.h>
#include <dwmapi.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace installer
{
	namespace
	{
		constexpr DWORD kDwmCornerPreferenceAttr = 33;
		constexpr DWORD kDwmBorderColorAttr = 34;
		constexpr DWORD kDwmRound = 2;

		// Shared logical layout coordinates (DIPs).
		constexpr float kTitlebarH = 46.0f;
		constexpr float kPadX = 24.0f;
		constexpr float kBodyW = SetupUi::kLogicalWidth - kPadX * 2.0f; // 420
		constexpr float kStepY = 66.0f;
		constexpr float kStepH = 26.0f;
		constexpr float kTitleY = 110.0f;
		constexpr float kDescY = 140.0f;
		constexpr float kCtaY = 356.0f;
		constexpr float kCtaH = 38.0f;

		// Input container geometry on the idle screen.
		constexpr float kInputY = 214.0f;
		constexpr float kInputH = 44.0f;
		constexpr float kPasteW = 58.0f;
		constexpr float kPasteH = 30.0f;
		constexpr float kPasteX = kPadX + kBodyW - 7.0f - kPasteW;
		constexpr float kPasteY = kInputY + (kInputH - kPasteH) * 0.5f;

		// Folder row geometry on the idle screen.
		constexpr float kFolderY = 270.0f;
		constexpr float kFolderH = 48.0f;
		constexpr float kChangeW = 64.0f;
		constexpr float kChangeH = 30.0f;
		constexpr float kChangeX = kPadX + kBodyW - 9.0f - kChangeW;
		constexpr float kChangeY = kFolderY + (kFolderH - kChangeH) * 0.5f;

		// Window caption controls.
		constexpr float kWinBtnW = 28.0f;
		constexpr float kWinBtnH = 24.0f;
		constexpr float kWinBtnY = (kTitlebarH - kWinBtnH) * 0.5f;
		constexpr float kCloseX = SetupUi::kLogicalWidth - 14.0f - kWinBtnW;
		constexpr float kMinX = kCloseX - 6.0f - kWinBtnW;

		template <typename T>
		void SafeRelease(T** ptr)
		{
			if (ptr && *ptr)
			{
				(*ptr)->Release();
				*ptr = nullptr;
			}
		}

		D2D1_COLOR_F Rgba(uint8_t r, uint8_t g, uint8_t b, float a = 1.0f)
		{
			return D2D1::ColorF(r / 255.0f, g / 255.0f, b / 255.0f, a);
		}

		bool FontFamilyExists(IDWriteFactory* factory, const wchar_t* name)
		{
			if (!factory || !name) return false;
			IDWriteFontCollection* collection = nullptr;
			if (FAILED(factory->GetSystemFontCollection(&collection, FALSE)) || !collection)
				return false;
			UINT32 idx = 0;
			BOOL exists = FALSE;
			collection->FindFamilyName(name, &idx, &exists);
			collection->Release();
			return exists != FALSE;
		}

		void ApplyEllipsisTrimming(IDWriteFactory* factory, IDWriteTextFormat* fmt)
		{
			if (!factory || !fmt) return;
			IDWriteInlineObject* sign = nullptr;
			if (SUCCEEDED(factory->CreateEllipsisTrimmingSign(fmt, &sign)) && sign)
			{
				DWRITE_TRIMMING trim{};
				trim.granularity = DWRITE_TRIMMING_GRANULARITY_CHARACTER;
				fmt->SetTrimming(&trim, sign);
				sign->Release();
			}
		}

		float MeasureTextWidth(IDWriteFactory* factory, IDWriteTextFormat* fmt, const std::wstring& text)
		{
			if (!factory || !fmt || text.empty()) return 0.0f;
			IDWriteTextLayout* layout = nullptr;
			if (FAILED(factory->CreateTextLayout(text.c_str(), (UINT32)text.size(), fmt, 400.0f, 40.0f, &layout)) || !layout)
				return 0.0f;
			DWRITE_TEXT_METRICS metrics{};
			layout->GetMetrics(&metrics);
			layout->Release();
			return metrics.widthIncludingTrailingWhitespace;
		}

		enum class PillTone
		{
			kDim,
			kActive,
			kOk,
		};

		struct PillSpec
		{
			std::wstring label;
			PillTone tone = PillTone::kDim;
		};

		void BuildStepPills(const UiModel& m, PillSpec out[3])
		{
			switch (m.view)
			{
			case UiView::kIdle:
				out[0] = { L"1 \u00B7 Code", PillTone::kActive };
				out[1] = { L"2 \u00B7 Approve", PillTone::kDim };
				out[2] = { L"3 \u00B7 Install", PillTone::kDim };
				break;
			case UiView::kFetch:
				out[0] = { m.stages[1] == StageState::kDone ? L"1 \u00B7 Verified" : L"1 \u00B7 Code",
					m.stages[1] == StageState::kDone ? PillTone::kOk : PillTone::kActive };
				out[1] = { L"2 \u00B7 Module",
					m.stages[1] == StageState::kDone ? PillTone::kActive : PillTone::kDim };
				out[2] = { L"3 \u00B7 Install", PillTone::kDim };
				break;
			case UiView::kApprove:
				out[0] = { L"1 \u00B7 Verified", PillTone::kOk };
				out[1] = { L"2 \u00B7 Approve", PillTone::kActive };
				out[2] = { L"3 \u00B7 Install", PillTone::kDim };
				break;
			case UiView::kInstall:
				out[0] = { L"1 \u00B7 Verified", PillTone::kOk };
				out[1] = { L"2 \u00B7 Approved", PillTone::kOk };
				out[2] = { L"3 \u00B7 Install", PillTone::kActive };
				break;
			case UiView::kDone:
				out[0] = { L"1 \u00B7 Verified", PillTone::kOk };
				out[1] = { L"2 \u00B7 Approved", PillTone::kOk };
				out[2] = { L"3 \u00B7 Ready", PillTone::kOk };
				break;
			case UiView::kError:
				if (m.error_stage == ErrorStage::kCode)
				{
					out[0] = { L"1 \u00B7 Code", PillTone::kActive };
					out[1] = { L"2 \u00B7 Approve", PillTone::kDim };
					out[2] = { L"3 \u00B7 Install", PillTone::kDim };
				}
				else if (m.error_stage == ErrorStage::kApprove)
				{
					out[0] = { L"1 \u00B7 Verified", PillTone::kOk };
					out[1] = { L"2 \u00B7 Blocked", PillTone::kActive };
					out[2] = { L"3 \u00B7 Install", PillTone::kDim };
				}
				else
				{
					out[0] = { L"1 \u00B7 Verified", PillTone::kOk };
					out[1] = { L"2 \u00B7 Approved", PillTone::kOk };
					out[2] = { L"3 \u00B7 Blocked", PillTone::kActive };
				}
				break;
			}
		}

		std::wstring FormatCountdown(uint64_t start_ms)
		{
			constexpr uint64_t kLifetimeSec = 10 * 60;
			uint64_t elapsed_sec = 0;
			if (start_ms != 0)
			{
				const uint64_t now = GetTickCount64();
				if (now > start_ms) elapsed_sec = (now - start_ms) / 1000;
			}
			const uint64_t rem = elapsed_sec < kLifetimeSec ? (kLifetimeSec - elapsed_sec) : 0;
			wchar_t buf[16] = {};
			swprintf_s(buf, L"%02u:%02u", (unsigned)(rem / 60), (unsigned)(rem % 60));
			return buf;
		}
	}

	SetupUi::SetupUi() = default;

	SetupUi::~SetupUi()
	{
		Shutdown();
	}

	bool SetupUi::Initialize(HWND hwnd, UiCallbacks callbacks)
	{
		hwnd_ = hwnd;
		callbacks_ = std::move(callbacks);
		edit_brush_ = CreateSolidBrush(RGB(5, 6, 8));

		if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d_factory_)))
			return false;
		if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
			reinterpret_cast<IUnknown**>(&dwrite_factory_))))
			return false;
		if (!CreateTextFormats())
			return false;

		if (hwnd_)
		{
			ApplyWindowChrome();
			RebuildEditFont();
		}
		RebuildHitRects();
		return true;
	}

	void SetupUi::Shutdown()
	{
		DiscardDeviceResources();
		SafeRelease(&fmt_brand_);
		SafeRelease(&fmt_pill_);
		SafeRelease(&fmt_title_);
		SafeRelease(&fmt_body_);
		SafeRelease(&fmt_label_);
		SafeRelease(&fmt_small_);
		SafeRelease(&fmt_btn_);
		SafeRelease(&fmt_cta_);
		SafeRelease(&fmt_mono_);
		SafeRelease(&fmt_mono_bold_);
		SafeRelease(&fmt_code_hero_);
		SafeRelease(&dwrite_factory_);
		SafeRelease(&d2d_factory_);
		if (edit_font_)
		{
			DeleteObject(edit_font_);
			edit_font_ = nullptr;
		}
		if (edit_brush_)
		{
			DeleteObject(edit_brush_);
			edit_brush_ = nullptr;
		}
		hwnd_ = nullptr;
		code_edit_ = nullptr;
	}

	void SetupUi::ApplyWindowChrome()
	{
		if (!hwnd_) return;
		DWORD pref = kDwmRound;
		if (SUCCEEDED(DwmSetWindowAttribute(hwnd_, kDwmCornerPreferenceAttr, &pref, sizeof(pref))))
		{
			win11_rounded_ = true;
			COLORREF border = RGB(38, 40, 48);
			DwmSetWindowAttribute(hwnd_, kDwmBorderColorAttr, &border, sizeof(border));
		}
		else
		{
			win11_rounded_ = false;
			MARGINS margins = { 0, 0, 0, 1 };
			DwmExtendFrameIntoClientArea(hwnd_, &margins);
		}
	}

	bool SetupUi::CreateTextFormats()
	{
		const wchar_t* sans = FontFamilyExists(dwrite_factory_, L"Segoe UI Variable Display")
			? L"Segoe UI Variable Display" : L"Segoe UI";
		const wchar_t* mono = FontFamilyExists(dwrite_factory_, L"Cascadia Mono")
			? L"Cascadia Mono" : L"Consolas";

		auto make_fmt = [&](const wchar_t* family, DWRITE_FONT_WEIGHT weight, float size,
			DWRITE_TEXT_ALIGNMENT align, DWRITE_PARAGRAPH_ALIGNMENT valign,
			DWRITE_WORD_WRAPPING wrap, bool ellipsis, IDWriteTextFormat** out) -> bool
		{
			if (FAILED(dwrite_factory_->CreateTextFormat(
				family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
				size, L"en-us", out)) || !*out)
				return false;
			(*out)->SetTextAlignment(align);
			(*out)->SetParagraphAlignment(valign);
			(*out)->SetWordWrapping(wrap);
			if (ellipsis) ApplyEllipsisTrimming(dwrite_factory_, *out);
			return true;
		};

		if (!make_fmt(sans, DWRITE_FONT_WEIGHT_SEMI_BOLD, 13.0f, DWRITE_TEXT_ALIGNMENT_LEADING,
			DWRITE_PARAGRAPH_ALIGNMENT_CENTER, DWRITE_WORD_WRAPPING_NO_WRAP, false, &fmt_brand_))
			return false;
		if (!make_fmt(sans, DWRITE_FONT_WEIGHT_SEMI_BOLD, 11.8f, DWRITE_TEXT_ALIGNMENT_CENTER,
			DWRITE_PARAGRAPH_ALIGNMENT_CENTER, DWRITE_WORD_WRAPPING_NO_WRAP, false, &fmt_pill_))
			return false;
		if (!make_fmt(sans, DWRITE_FONT_WEIGHT_BOLD, 19.5f, DWRITE_TEXT_ALIGNMENT_LEADING,
			DWRITE_PARAGRAPH_ALIGNMENT_NEAR, DWRITE_WORD_WRAPPING_NO_WRAP, true, &fmt_title_))
			return false;
		if (!make_fmt(sans, DWRITE_FONT_WEIGHT_REGULAR, 13.2f, DWRITE_TEXT_ALIGNMENT_LEADING,
			DWRITE_PARAGRAPH_ALIGNMENT_NEAR, DWRITE_WORD_WRAPPING_WRAP, false, &fmt_body_))
			return false;
		fmt_body_->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, 18.8f, 14.4f);

		if (!make_fmt(sans, DWRITE_FONT_WEIGHT_SEMI_BOLD, 12.5f, DWRITE_TEXT_ALIGNMENT_LEADING,
			DWRITE_PARAGRAPH_ALIGNMENT_CENTER, DWRITE_WORD_WRAPPING_NO_WRAP, true, &fmt_label_))
			return false;
		if (!make_fmt(sans, DWRITE_FONT_WEIGHT_REGULAR, 12.0f, DWRITE_TEXT_ALIGNMENT_LEADING,
			DWRITE_PARAGRAPH_ALIGNMENT_CENTER, DWRITE_WORD_WRAPPING_NO_WRAP, true, &fmt_small_))
			return false;
		if (!make_fmt(sans, DWRITE_FONT_WEIGHT_SEMI_BOLD, 12.0f, DWRITE_TEXT_ALIGNMENT_CENTER,
			DWRITE_PARAGRAPH_ALIGNMENT_CENTER, DWRITE_WORD_WRAPPING_NO_WRAP, false, &fmt_btn_))
			return false;
		if (!make_fmt(sans, DWRITE_FONT_WEIGHT_SEMI_BOLD, 13.0f, DWRITE_TEXT_ALIGNMENT_CENTER,
			DWRITE_PARAGRAPH_ALIGNMENT_CENTER, DWRITE_WORD_WRAPPING_NO_WRAP, false, &fmt_cta_))
			return false;
		if (!make_fmt(mono, DWRITE_FONT_WEIGHT_REGULAR, 12.2f, DWRITE_TEXT_ALIGNMENT_LEADING,
			DWRITE_PARAGRAPH_ALIGNMENT_CENTER, DWRITE_WORD_WRAPPING_NO_WRAP, true, &fmt_mono_))
			return false;
		if (!make_fmt(mono, DWRITE_FONT_WEIGHT_BOLD, 12.5f, DWRITE_TEXT_ALIGNMENT_LEADING,
			DWRITE_PARAGRAPH_ALIGNMENT_CENTER, DWRITE_WORD_WRAPPING_NO_WRAP, true, &fmt_mono_bold_))
			return false;
		if (!make_fmt(mono, DWRITE_FONT_WEIGHT_BOLD, 27.0f, DWRITE_TEXT_ALIGNMENT_CENTER,
			DWRITE_PARAGRAPH_ALIGNMENT_CENTER, DWRITE_WORD_WRAPPING_NO_WRAP, false, &fmt_code_hero_))
			return false;

		return true;
	}

	void SetupUi::RebuildEditFont()
	{
		if (edit_font_)
		{
			DeleteObject(edit_font_);
			edit_font_ = nullptr;
		}
		const int height = -MulDiv(10, (int)dpi_, 72);
		const wchar_t* mono = FontFamilyExists(dwrite_factory_, L"Cascadia Mono")
			? L"Cascadia Mono" : L"Consolas";
		edit_font_ = CreateFontW(height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
			DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
			CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, mono);
		if (code_edit_ && edit_font_)
			SendMessageW(code_edit_, WM_SETFONT, (WPARAM)edit_font_, TRUE);
	}

	bool SetupUi::EnsureDeviceResources()
	{
		if (rt_) return true;
		if (!hwnd_ || !d2d_factory_) return false;

		RECT rc{};
		GetClientRect(hwnd_, &rc);
		const D2D1_SIZE_U size = D2D1::SizeU((UINT32)(rc.right - rc.left), (UINT32)(rc.bottom - rc.top));
		D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
			D2D1_RENDER_TARGET_TYPE_DEFAULT,
			D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
			(float)dpi_, (float)dpi_);
		D2D1_HWND_RENDER_TARGET_PROPERTIES hwnd_props = D2D1::HwndRenderTargetProperties(
			hwnd_, size, D2D1_PRESENT_OPTIONS_NONE);

		if (FAILED(d2d_factory_->CreateHwndRenderTarget(props, hwnd_props, &rt_)) || !rt_)
			return false;
		rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
		return true;
	}

	void SetupUi::DiscardDeviceResources()
	{
		SafeRelease(&rt_);
	}

	void SetupUi::AttachCodeEdit(HWND edit)
	{
		code_edit_ = edit;
		if (code_edit_ && edit_font_)
			SendMessageW(code_edit_, WM_SETFONT, (WPARAM)edit_font_, TRUE);
		UpdateLayout();
	}

	void SetupUi::SetDpi(UINT dpi)
	{
		if (dpi == 0) dpi = 96;
		dpi_ = dpi;
		if (rt_)
			rt_->SetDpi((float)dpi_, (float)dpi_);
		RebuildEditFont();
		UpdateLayout();
		Invalidate();
	}

	void SetupUi::SetModel(const UiModel& model)
	{
		const UiView prev = model_.view;
		model_ = model;
		if (prev != model_.view)
		{
			hovered_ = ControlId::kNone;
			pressed_ = ControlId::kNone;
		}
		RebuildHitRects();
		UpdateLayout();
		Invalidate();
	}

	void SetupUi::UpdateLayout()
	{
		if (!hwnd_) return;
		if (rt_)
		{
			RECT rc{};
			GetClientRect(hwnd_, &rc);
			rt_->Resize(D2D1::SizeU((UINT32)(rc.right - rc.left), (UINT32)(rc.bottom - rc.top)));
		}
		if (code_edit_)
		{
			if (model_.view == UiView::kIdle)
			{
				const float s = Scale();
				const int x = (int)std::lround((kPadX + 12.0f) * s);
				const int y = (int)std::lround((kInputY + 14.0f) * s);
				const int w = (int)std::lround((kPasteX - (kPadX + 12.0f) - 10.0f) * s);
				const int h = (int)std::lround(18.0f * s);
				SetWindowPos(code_edit_, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
				ShowWindow(code_edit_, SW_SHOW);
			}
			else
			{
				ShowWindow(code_edit_, SW_HIDE);
			}
		}
	}

	void SetupUi::Invalidate()
	{
		if (hwnd_)
			InvalidateRect(hwnd_, nullptr, FALSE);
	}

	bool SetupUi::NeedsTimer() const
	{
		return model_.view == UiView::kFetch ||
			model_.view == UiView::kInstall ||
			model_.view == UiView::kApprove;
	}

	void SetupUi::Tick()
	{
		bool dirty = false;
		if (model_.view == UiView::kFetch || model_.view == UiView::kInstall)
		{
			const float diff = model_.progress_target - model_.progress_display;
			if (std::fabs(diff) > 0.002f)
				model_.progress_display += diff * 0.16f;
			else
				model_.progress_display = model_.progress_target;
			model_.shimmer_phase += 0.025f;
			if (model_.shimmer_phase > 1.4f) model_.shimmer_phase = -0.4f;
			dirty = true;
		}
		else if (model_.view == UiView::kApprove)
		{
			dirty = true;
		}
		if (dirty) Invalidate();
	}

	void SetupUi::RebuildHitRects()
	{
		hit_count_ = 0;
		auto push = [&](ControlId id, float l, float t, float r, float b, bool enabled = true)
		{
			if (hit_count_ < sizeof(hits_) / sizeof(hits_[0]))
				hits_[hit_count_++] = { id, l, t, r, b, enabled };
		};

		push(ControlId::kMinimize, kMinX, kWinBtnY, kMinX + kWinBtnW, kWinBtnY + kWinBtnH, true);
		push(ControlId::kClose, kCloseX, kWinBtnY, kCloseX + kWinBtnW, kWinBtnY + kWinBtnH, true);

		switch (model_.view)
		{
		case UiView::kIdle:
			push(ControlId::kPaste, kPasteX, kPasteY, kPasteX + kPasteW, kPasteY + kPasteH, true);
			push(ControlId::kChangeDir, kChangeX, kChangeY, kChangeX + kChangeW, kChangeY + kChangeH, true);
			push(ControlId::kPrimaryCta, kPadX + kBodyW - 146.0f, kCtaY, kPadX + kBodyW, kCtaY + kCtaH, true);
			break;
		case UiView::kFetch:
			push(ControlId::kCancelRight, kPadX + kBodyW - 92.0f, kCtaY + 2.0f, kPadX + kBodyW, kCtaY + 36.0f, !model_.cancelling);
			break;
		case UiView::kApprove:
			push(ControlId::kSecondaryLeft, kPadX, kCtaY + 2.0f, kPadX + 90.0f, kCtaY + 36.0f, !model_.approval_code.empty());
			push(ControlId::kApproveCancel, kPadX + 98.0f, kCtaY + 2.0f, kPadX + 168.0f, kCtaY + 36.0f, !model_.cancelling);
			push(ControlId::kPrimaryCta, kPadX + kBodyW - 172.0f, kCtaY, kPadX + kBodyW, kCtaY + kCtaH, model_.approval_has_url);
			break;
		case UiView::kInstall:
			break;
		case UiView::kDone:
			push(ControlId::kPrimaryCta, kPadX + kBodyW - 138.0f, kCtaY, kPadX + kBodyW, kCtaY + kCtaH, true);
			break;
		case UiView::kError:
			push(ControlId::kSecondaryLeft, kPadX, kCtaY + 2.0f, kPadX + 108.0f, kCtaY + 36.0f, true);
			push(ControlId::kPrimaryCta, kPadX + kBodyW - 144.0f, kCtaY, kPadX + kBodyW, kCtaY + kCtaH, true);
			break;
		}
	}

	SetupUi::ControlId SetupUi::HitTest(float dip_x, float dip_y) const
	{
		for (size_t i = 0; i < hit_count_; ++i)
		{
			const HitRect& h = hits_[i];
			if (h.enabled && dip_x >= h.left && dip_x <= h.right && dip_y >= h.top && dip_y <= h.bottom)
				return h.id;
		}
		return ControlId::kNone;
	}

	LRESULT SetupUi::HandleNcHitTest(POINT screen_pt) const
	{
		if (!hwnd_) return HTCLIENT;
		POINT pt = screen_pt;
		ScreenToClient(hwnd_, &pt);
		const float s = Scale();
		const float x = pt.x / s;
		const float y = pt.y / s;

		if (y >= 0.0f && y < kTitlebarH && HitTest(x, y) == ControlId::kNone)
			return HTCAPTION;
		return HTCLIENT;
	}

	bool SetupUi::HandleMouseMove(POINT client_pt)
	{
		if (hwnd_ && !tracking_mouse_)
		{
			TRACKMOUSEEVENT tme{};
			tme.cbSize = sizeof(tme);
			tme.dwFlags = TME_LEAVE;
			tme.hwndTrack = hwnd_;
			if (TrackMouseEvent(&tme))
				tracking_mouse_ = true;
		}
		const float s = Scale();
		const ControlId next = HitTest(client_pt.x / s, client_pt.y / s);
		if (next != hovered_)
		{
			hovered_ = next;
			Invalidate();
			return true;
		}
		return false;
	}

	void SetupUi::HandleMouseLeave()
	{
		tracking_mouse_ = false;
		if (hovered_ != ControlId::kNone)
		{
			hovered_ = ControlId::kNone;
			Invalidate();
		}
	}

	bool SetupUi::HandleLButtonDown(POINT client_pt)
	{
		const float s = Scale();
		const float x = client_pt.x / s;
		const float y = client_pt.y / s;
		const ControlId id = HitTest(x, y);
		if (id != ControlId::kNone)
		{
			pressed_ = id;
			if (hwnd_) SetCapture(hwnd_);
			Invalidate();
			return true;
		}
		// Clicking anywhere inside the code input well focuses the child edit.
		if (model_.view == UiView::kIdle && code_edit_ &&
			x >= kPadX && x < kPasteX && y >= kInputY && y <= kInputY + kInputH)
		{
			SetFocus(code_edit_);
			return true;
		}
		return false;
	}

	bool SetupUi::HandleLButtonUp(POINT client_pt)
	{
		if (pressed_ == ControlId::kNone) return false;
		const ControlId was = pressed_;
		pressed_ = ControlId::kNone;
		if (hwnd_ && GetCapture() == hwnd_)
			ReleaseCapture();

		const float s = Scale();
		const ControlId now = HitTest(client_pt.x / s, client_pt.y / s);
		hovered_ = now;
		Invalidate();
		if (now == was)
			InvokeControl(was);
		return true;
	}

	bool SetupUi::HandleSetCursor(HWND hwnd, UINT hit_test) const
	{
		if (hit_test != HTCLIENT) return false;
		POINT pt{};
		GetCursorPos(&pt);
		ScreenToClient(hwnd, &pt);
		const float s = Scale();
		const ControlId id = HitTest(pt.x / s, pt.y / s);
		if (id != ControlId::kNone)
		{
			SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_HAND));
			return true;
		}
		if (model_.view == UiView::kIdle)
		{
			const float x = pt.x / s;
			const float y = pt.y / s;
			if (x >= kPadX && x < kPasteX && y >= kInputY && y <= kInputY + kInputH)
			{
				SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_IBEAM));
				return true;
			}
		}
		SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW));
		return true;
	}

	bool SetupUi::HandleKeyDown(WPARAM vk)
	{
		if (vk == VK_RETURN)
		{
			if (model_.view == UiView::kIdle && callbacks_.on_start) { callbacks_.on_start(); return true; }
			if (model_.view == UiView::kDone && callbacks_.on_close) { callbacks_.on_close(); return true; }
			if (model_.view == UiView::kApprove && model_.approval_has_url && callbacks_.on_open_approval)
			{
				callbacks_.on_open_approval();
				return true;
			}
			if (model_.view == UiView::kError)
			{
				if (model_.can_retry && callbacks_.on_retry) callbacks_.on_retry();
				else if (callbacks_.on_back_to_idle) callbacks_.on_back_to_idle();
				return true;
			}
		}
		else if (vk == VK_ESCAPE)
		{
			if ((model_.view == UiView::kIdle || model_.view == UiView::kDone) && callbacks_.on_close)
			{
				callbacks_.on_close();
				return true;
			}
		}
		return false;
	}

	void SetupUi::InvokeControl(ControlId id)
	{
		switch (id)
		{
		case ControlId::kMinimize:
			if (callbacks_.on_minimize) callbacks_.on_minimize();
			break;
		case ControlId::kClose:
			if (callbacks_.on_close) callbacks_.on_close();
			break;
		case ControlId::kPaste:
			if (callbacks_.on_paste) callbacks_.on_paste();
			break;
		case ControlId::kChangeDir:
			if (callbacks_.on_browse) callbacks_.on_browse();
			break;
		case ControlId::kCancelRight:
		case ControlId::kApproveCancel:
			if (callbacks_.on_cancel) callbacks_.on_cancel();
			break;
		case ControlId::kSecondaryLeft:
			if (model_.view == UiView::kApprove && callbacks_.on_copy_code)
				callbacks_.on_copy_code();
			else if (model_.view == UiView::kError && callbacks_.on_back_to_idle)
				callbacks_.on_back_to_idle();
			break;
		case ControlId::kPrimaryCta:
			if (model_.view == UiView::kIdle && callbacks_.on_start)
				callbacks_.on_start();
			else if (model_.view == UiView::kApprove && callbacks_.on_open_approval)
				callbacks_.on_open_approval();
			else if (model_.view == UiView::kDone && callbacks_.on_close)
				callbacks_.on_close();
			else if (model_.view == UiView::kError)
			{
				if (model_.can_retry && callbacks_.on_retry) callbacks_.on_retry();
				else if (callbacks_.on_back_to_idle) callbacks_.on_back_to_idle();
			}
			break;
		default:
			break;
		}
	}

	void SetupUi::Paint()
	{
		if (!hwnd_) return;
		PAINTSTRUCT ps{};
		BeginPaint(hwnd_, &ps);
		if (EnsureDeviceResources())
		{
			rt_->BeginDraw();
			PaintToTarget(rt_, kLogicalWidth, kLogicalHeight, false, L"");
			const HRESULT hr = rt_->EndDraw();
			if (hr == D2DERR_RECREATE_TARGET)
			{
				DiscardDeviceResources();
				Invalidate();
			}
		}
		EndPaint(hwnd_, &ps);
	}

	void SetupUi::PaintToTarget(ID2D1RenderTarget* rt, float width, float height,
	                            bool draw_code_text, const std::wstring& code_preview)
	{
		if (!rt || !dwrite_factory_) return;

		ID2D1SolidColorBrush* brush = nullptr;
		if (FAILED(rt->CreateSolidColorBrush(Rgba(255, 255, 255), &brush)) || !brush)
			return;

		ID2D1Factory* factory = nullptr;
		rt->GetFactory(&factory);

		ID2D1StrokeStyle* round_cap = nullptr;
		if (factory)
		{
			D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties(
				D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
				D2D1_LINE_JOIN_ROUND);
			factory->CreateStrokeStyle(sp, nullptr, 0, &round_cap);
		}

		auto set_color = [&](D2D1_COLOR_F c) { brush->SetColor(c); };

		auto draw_text = [&](const std::wstring& text, IDWriteTextFormat* fmt,
			float l, float t, float r, float b, D2D1_COLOR_F color)
		{
			if (!fmt || text.empty() || r <= l || b <= t) return;
			IDWriteTextLayout* layout = nullptr;
			if (FAILED(dwrite_factory_->CreateTextLayout(
				text.c_str(), (UINT32)text.size(), fmt, r - l, b - t, &layout)) || !layout)
				return;
			set_color(color);
			rt->DrawTextLayout(D2D1::Point2F(l, t), layout, brush, D2D1_DRAW_TEXT_OPTIONS_CLIP);
			layout->Release();
		};

		auto draw_mini_btn = [&](ControlId id, const std::wstring& label,
			float l, float t, float r, float b, float radius, bool enabled = true)
		{
			const bool hot = enabled && hovered_ == id;
			const bool down = enabled && pressed_ == id;
			D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(D2D1::RectF(l, t, r, b), radius, radius);
			set_color(!enabled ? Rgba(16, 18, 25, 0.65f)
				: (down ? Rgba(15, 17, 24) : (hot ? Rgba(26, 30, 42) : Rgba(19, 22, 32))));
			rt->FillRoundedRectangle(rr, brush);
			set_color(!enabled ? Rgba(255, 255, 255, 0.06f)
				: (hot ? Rgba(255, 255, 255, 0.24f) : Rgba(255, 255, 255, 0.12f)));
			rt->DrawRoundedRectangle(
				D2D1::RoundedRect(D2D1::RectF(l + 0.5f, t + 0.5f, r - 0.5f, b - 0.5f), radius, radius),
				brush, 1.0f);
			draw_text(label, fmt_btn_, l, t, r, b,
				!enabled ? Rgba(110, 117, 130) : (hot ? Rgba(255, 255, 255) : Rgba(229, 231, 235)));
		};

		auto draw_primary_cta = [&](ControlId id, const std::wstring& label,
			float l, float t, float r, float b, bool enabled = true)
		{
			const float rad = (b - t) * 0.5f;
			const bool hot = enabled && hovered_ == id;
			const bool down = enabled && pressed_ == id;
			D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(D2D1::RectF(l, t, r, b), rad, rad);

			if (!enabled)
			{
				set_color(Rgba(72, 24, 30, 0.65f));
				rt->FillRoundedRectangle(rr, brush);
				draw_text(label, fmt_cta_, l, t, r, b, Rgba(180, 150, 155));
				return;
			}

			D2D1_GRADIENT_STOP stops[2] = {
				{ 0.0f, down ? Rgba(172, 20, 32) : (hot ? Rgba(224, 31, 46) : Rgba(207, 25, 39)) },
				{ 1.0f, down ? Rgba(138, 14, 24) : (hot ? Rgba(182, 20, 32) : Rgba(168, 18, 29)) },
			};
			ID2D1GradientStopCollection* gsc = nullptr;
			ID2D1LinearGradientBrush* grad = nullptr;
			if (SUCCEEDED(rt->CreateGradientStopCollection(stops, 2, &gsc)) && gsc)
			{
				rt->CreateLinearGradientBrush(
					D2D1::LinearGradientBrushProperties(D2D1::Point2F(l, t), D2D1::Point2F(l, b)),
					gsc, &grad);
				gsc->Release();
			}
			if (grad)
			{
				rt->FillRoundedRectangle(rr, grad);
				grad->Release();
			}
			else
			{
				set_color(Rgba(200, 25, 38));
				rt->FillRoundedRectangle(rr, brush);
			}

			// Top bevel sheen along the pill rim (stronger on top, fading down).
			D2D1_GRADIENT_STOP rim_stops[3] = {
				{ 0.0f, Rgba(255, 255, 255, hot ? 0.30f : 0.22f) },
				{ 0.45f, Rgba(255, 255, 255, 0.03f) },
				{ 1.0f, Rgba(0, 0, 0, 0.22f) },
			};
			ID2D1GradientStopCollection* rim_gsc = nullptr;
			ID2D1LinearGradientBrush* rim_grad = nullptr;
			if (SUCCEEDED(rt->CreateGradientStopCollection(rim_stops, 3, &rim_gsc)) && rim_gsc)
			{
				rt->CreateLinearGradientBrush(
					D2D1::LinearGradientBrushProperties(D2D1::Point2F(l, t), D2D1::Point2F(l, b)),
					rim_gsc, &rim_grad);
				rim_gsc->Release();
			}
			if (rim_grad)
			{
				rt->DrawRoundedRectangle(
					D2D1::RoundedRect(D2D1::RectF(l + 0.5f, t + 0.5f, r - 0.5f, b - 0.5f), rad - 0.5f, rad - 0.5f),
					rim_grad, 1.0f);
				rim_grad->Release();
			}
			draw_text(label, fmt_cta_, l, t, r, b, Rgba(255, 255, 255));
		};

		// Optional rounded clip when rendering offscreen previews.
		ID2D1RoundedRectangleGeometry* clip_geo = nullptr;
		const bool offscreen_frame = (hwnd_ == nullptr);
		if (offscreen_frame && factory)
		{
			rt->Clear(Rgba(0, 0, 0, 0.0f));
			if (SUCCEEDED(factory->CreateRoundedRectangleGeometry(
				D2D1::RoundedRect(D2D1::RectF(0.0f, 0.0f, width, height), 16.0f, 16.0f), &clip_geo)) && clip_geo)
			{
				rt->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), clip_geo), nullptr);
			}
		}

		// Base obsidian canvas (#090a0d).
		set_color(Rgba(9, 10, 13));
		rt->FillRectangle(D2D1::RectF(0.0f, 0.0f, width, height), brush);

		// Top-center subtle crimson radial wash.
		{
			D2D1_GRADIENT_STOP stops[3] = {
				{ 0.0f, Rgba(225, 29, 44, 0.13f) },
				{ 0.58f, Rgba(225, 29, 44, 0.035f) },
				{ 1.0f, Rgba(225, 29, 44, 0.0f) },
			};
			ID2D1GradientStopCollection* gsc = nullptr;
			ID2D1RadialGradientBrush* rad = nullptr;
			if (SUCCEEDED(rt->CreateGradientStopCollection(stops, 3, &gsc)) && gsc)
			{
				rt->CreateRadialGradientBrush(
					D2D1::RadialGradientBrushProperties(
						D2D1::Point2F(width * 0.5f, 0.0f),
						D2D1::Point2F(0.0f, 0.0f),
						235.0f, 135.0f),
					gsc, &rad);
				gsc->Release();
			}
			if (rad)
			{
				rt->FillRectangle(D2D1::RectF(0.0f, 0.0f, width, 165.0f), rad);
				rad->Release();
			}
		}

		// Subtle inner top edge sheen.
		set_color(Rgba(255, 255, 255, 0.055f));
		rt->DrawLine(D2D1::Point2F(0.0f, 0.5f), D2D1::Point2F(width, 0.5f), brush, 1.0f);

		// ---------------------------------------------------------------------
		// Titlebar
		// ---------------------------------------------------------------------
		{
			// Crimson rounded square brand mark with crisp geometric diamond.
			const float gx = 18.0f;
			const float gy = 13.0f;
			const float gs = 20.0f;
			D2D1_ROUNDED_RECT mark = D2D1::RoundedRect(D2D1::RectF(gx, gy, gx + gs, gy + gs), 6.0f, 6.0f);
			D2D1_GRADIENT_STOP stops[2] = {
				{ 0.0f, Rgba(225, 29, 44) },
				{ 1.0f, Rgba(159, 18, 29) },
			};
			ID2D1GradientStopCollection* gsc = nullptr;
			ID2D1LinearGradientBrush* grad = nullptr;
			if (SUCCEEDED(rt->CreateGradientStopCollection(stops, 2, &gsc)) && gsc)
			{
				rt->CreateLinearGradientBrush(
					D2D1::LinearGradientBrushProperties(D2D1::Point2F(gx, gy), D2D1::Point2F(gx + gs, gy + gs)),
					gsc, &grad);
				gsc->Release();
			}
			if (grad)
			{
				rt->FillRoundedRectangle(mark, grad);
				grad->Release();
			}
			else
			{
				set_color(Rgba(225, 29, 44));
				rt->FillRoundedRectangle(mark, brush);
			}

			const float cx = gx + gs * 0.5f;
			const float cy = gy + gs * 0.5f;
			const float dr = 4.6f;
			set_color(Rgba(255, 255, 255));
			rt->DrawLine(D2D1::Point2F(cx, cy - dr), D2D1::Point2F(cx + dr, cy), brush, 1.45f, round_cap);
			rt->DrawLine(D2D1::Point2F(cx + dr, cy), D2D1::Point2F(cx, cy + dr), brush, 1.45f, round_cap);
			rt->DrawLine(D2D1::Point2F(cx, cy + dr), D2D1::Point2F(cx - dr, cy), brush, 1.45f, round_cap);
			rt->DrawLine(D2D1::Point2F(cx - dr, cy), D2D1::Point2F(cx, cy - dr), brush, 1.45f, round_cap);

			draw_text(L"Utility Setup", fmt_brand_, gx + gs + 10.0f, 0.0f, 240.0f, kTitlebarH, Rgba(229, 231, 235));

			// Minimize button.
			const bool min_hot = hovered_ == ControlId::kMinimize;
			const bool min_down = pressed_ == ControlId::kMinimize;
			if (min_hot || min_down)
			{
				set_color(min_down ? Rgba(255, 255, 255, 0.12f) : Rgba(255, 255, 255, 0.07f));
				rt->FillRoundedRectangle(
					D2D1::RoundedRect(D2D1::RectF(kMinX, kWinBtnY, kMinX + kWinBtnW, kWinBtnY + kWinBtnH), 6.0f, 6.0f),
					brush);
			}
			set_color(min_hot ? Rgba(255, 255, 255) : Rgba(148, 156, 169));
			const float my = kWinBtnY + kWinBtnH * 0.5f;
			rt->DrawLine(D2D1::Point2F(kMinX + 9.0f, my), D2D1::Point2F(kMinX + kWinBtnW - 9.0f, my),
				brush, 1.4f, round_cap);

			// Close button.
			const bool cls_hot = hovered_ == ControlId::kClose;
			const bool cls_down = pressed_ == ControlId::kClose;
			if (cls_hot || cls_down)
			{
				set_color(cls_down ? Rgba(200, 25, 38, 0.85f) : Rgba(225, 29, 44, 0.24f));
				rt->FillRoundedRectangle(
					D2D1::RoundedRect(D2D1::RectF(kCloseX, kWinBtnY, kCloseX + kWinBtnW, kWinBtnY + kWinBtnH), 6.0f, 6.0f),
					brush);
			}
			set_color(cls_hot ? Rgba(255, 255, 255) : Rgba(148, 156, 169));
			const float ccx = kCloseX + kWinBtnW * 0.5f;
			const float ccy = kWinBtnY + kWinBtnH * 0.5f;
			const float xr = 4.0f;
			rt->DrawLine(D2D1::Point2F(ccx - xr, ccy - xr), D2D1::Point2F(ccx + xr, ccy + xr), brush, 1.45f, round_cap);
			rt->DrawLine(D2D1::Point2F(ccx + xr, ccy - xr), D2D1::Point2F(ccx - xr, ccy + xr), brush, 1.45f, round_cap);

			// Titlebar bottom separator.
			set_color(Rgba(255, 255, 255, 0.06f));
			rt->DrawLine(D2D1::Point2F(0.0f, kTitlebarH - 0.5f), D2D1::Point2F(width, kTitlebarH - 0.5f), brush, 1.0f);
		}

		// ---------------------------------------------------------------------
		// Step Pills Row
		// ---------------------------------------------------------------------
		{
			PillSpec pills[3];
			BuildStepPills(model_, pills);
			float widths[3] = {};
			for (int i = 0; i < 3; ++i)
			{
				const float tw = MeasureTextWidth(dwrite_factory_, fmt_pill_, pills[i].label);
				widths[i] = std::max(84.0f, std::ceil(tw) + 22.0f);
			}
			const float lefts[3] = {
				kPadX,
				kPadX + (kBodyW - widths[1]) * 0.5f,
				kPadX + kBodyW - widths[2],
			};

			// Connecting separators.
			const float sep_y = kStepY + kStepH * 0.5f;
			set_color(Rgba(255, 255, 255, 0.08f));
			rt->DrawLine(D2D1::Point2F(lefts[0] + widths[0] + 8.0f, sep_y),
				D2D1::Point2F(lefts[1] - 8.0f, sep_y), brush, 1.0f);
			rt->DrawLine(D2D1::Point2F(lefts[1] + widths[1] + 8.0f, sep_y),
				D2D1::Point2F(lefts[2] - 8.0f, sep_y), brush, 1.0f);

			for (int i = 0; i < 3; ++i)
			{
				const float l = lefts[i];
				const float r = l + widths[i];
				D2D1_ROUNDED_RECT pr = D2D1::RoundedRect(D2D1::RectF(l, kStepY, r, kStepY + kStepH), 13.0f, 13.0f);
				D2D1_COLOR_F fill = Rgba(255, 255, 255, 0.05f);
				D2D1_COLOR_F stroke = Rgba(255, 255, 255, 0.0f);
				D2D1_COLOR_F fg = Rgba(148, 156, 169);

				if (pills[i].tone == PillTone::kActive)
				{
					fill = Rgba(225, 29, 44, 0.16f);
					stroke = Rgba(225, 29, 44, 0.36f);
					fg = Rgba(254, 205, 211);
				}
				else if (pills[i].tone == PillTone::kOk)
				{
					fill = Rgba(52, 211, 153, 0.13f);
					stroke = Rgba(52, 211, 153, 0.24f);
					fg = Rgba(52, 211, 153);
				}

				set_color(fill);
				rt->FillRoundedRectangle(pr, brush);
				if (stroke.a > 0.0f)
				{
					set_color(stroke);
					rt->DrawRoundedRectangle(
						D2D1::RoundedRect(D2D1::RectF(l + 0.5f, kStepY + 0.5f, r - 0.5f, kStepY + kStepH - 0.5f), 12.5f, 12.5f),
						brush, 1.0f);
				}
				draw_text(pills[i].label, fmt_pill_, l, kStepY, r, kStepY + kStepH, fg);
			}
		}

		// ---------------------------------------------------------------------
		// View-Specific Body & Footer
		// ---------------------------------------------------------------------
		switch (model_.view)
		{
		case UiView::kIdle:
		{
			draw_text(L"Enroll this PC", fmt_title_, kPadX, kTitleY, kPadX + kBodyW, kTitleY + 26.0f, Rgba(243, 244, 246));
			draw_text(L"Paste the single-use setup code from your dashboard. Once finished, launching in-game is automatic.",
				fmt_body_, kPadX, kDescY, kPadX + kBodyW, kDescY + 42.0f, Rgba(176, 183, 195));

			// Field label + live badge.
			draw_text(L"Setup code", fmt_label_, kPadX, 188.0f, kPadX + 180.0f, 208.0f, Rgba(229, 231, 235));
			std::wstring badge;
			D2D1_COLOR_F badge_color = Rgba(148, 156, 169);
			if (model_.clipboard_detected && model_.code_valid)
			{
				badge = L"Detected from clipboard";
				badge_color = Rgba(52, 211, 153);
			}
			else if (model_.code_valid)
			{
				badge = L"Valid format";
				badge_color = Rgba(52, 211, 153);
			}
			else if (!model_.inline_hint.empty())
			{
				badge = L"43 characters required";
				badge_color = Rgba(253, 164, 175);
			}
			else if (model_.code_len > 0)
			{
				badge = std::to_wstring(model_.code_len) + L" / 43";
				badge_color = Rgba(148, 156, 169);
			}
			if (!badge.empty())
			{
				fmt_label_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
				draw_text(badge, fmt_label_, kPadX + 190.0f, 188.0f, kPadX + kBodyW, 208.0f, badge_color);
				fmt_label_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
			}

			// Input well.
			D2D1_ROUNDED_RECT inp = D2D1::RoundedRect(
				D2D1::RectF(kPadX, kInputY, kPadX + kBodyW, kInputY + kInputH), 12.0f, 12.0f);
			set_color(Rgba(5, 6, 8));
			rt->FillRoundedRectangle(inp, brush);
			D2D1_COLOR_F inp_border = model_.code_focused
				? Rgba(225, 29, 44, 0.78f)
				: (!model_.inline_hint.empty() ? Rgba(244, 63, 94, 0.55f) : Rgba(255, 255, 255, 0.14f));
			set_color(inp_border);
			rt->DrawRoundedRectangle(
				D2D1::RoundedRect(D2D1::RectF(kPadX + 0.5f, kInputY + 0.5f, kPadX + kBodyW - 0.5f, kInputY + kInputH - 0.5f), 11.5f, 11.5f),
				brush, 1.0f);

			if (draw_code_text)
			{
				const std::wstring preview = code_preview.empty() ? L"Paste 43-character setup code" : code_preview;
				draw_text(preview, fmt_mono_, kPadX + 12.0f, kInputY, kPasteX - 8.0f, kInputY + kInputH,
					code_preview.empty() ? Rgba(100, 108, 122) : Rgba(249, 250, 251));
			}

			draw_mini_btn(ControlId::kPaste, L"Paste", kPasteX, kPasteY, kPasteX + kPasteW, kPasteY + kPasteH, 8.0f);

			// Folder row.
			D2D1_ROUNDED_RECT fld = D2D1::RoundedRect(
				D2D1::RectF(kPadX, kFolderY, kPadX + kBodyW, kFolderY + kFolderH), 12.0f, 12.0f);
			set_color(Rgba(255, 255, 255, 0.032f));
			rt->FillRoundedRectangle(fld, brush);
			set_color(Rgba(255, 255, 255, 0.075f));
			rt->DrawRoundedRectangle(
				D2D1::RoundedRect(D2D1::RectF(kPadX + 0.5f, kFolderY + 0.5f, kPadX + kBodyW - 0.5f, kFolderY + kFolderH - 0.5f), 11.5f, 11.5f),
				brush, 1.0f);

			set_color(model_.rtss_detected ? Rgba(52, 211, 153) : Rgba(251, 191, 36));
			rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(kPadX + 15.5f, kFolderY + kFolderH * 0.5f), 3.5f, 3.5f), brush);

			if (model_.rtss_detected)
			{
				draw_text(model_.rtss_dir, fmt_small_, kPadX + 28.0f, kFolderY, kChangeX - 10.0f, kFolderY + kFolderH,
					Rgba(176, 183, 195));
			}
			else
			{
				draw_text(model_.rtss_dir, fmt_small_, kPadX + 28.0f, kFolderY + 6.0f, kChangeX - 10.0f, kFolderY + 25.0f,
					Rgba(176, 183, 195));
				draw_text(L"RTSS will install automatically on first run", fmt_small_,
					kPadX + 28.0f, kFolderY + 24.0f, kChangeX - 10.0f, kFolderY + 42.0f, Rgba(251, 191, 36));
			}

			draw_mini_btn(ControlId::kChangeDir, L"Change", kChangeX, kChangeY, kChangeX + kChangeW, kChangeY + kChangeH, 8.0f);

			if (!model_.inline_hint.empty())
			{
				draw_text(model_.inline_hint, fmt_small_, kPadX, 326.0f, kPadX + kBodyW, 346.0f, Rgba(253, 164, 175));
			}

			// Footer.
			const std::wstring meta = std::wstring(model_.elevated ? L"Elevated" : L"Standard") +
				L" \u00B7 v" + (model_.version.empty() ? L"1.5.8" : model_.version);
			draw_text(meta, fmt_small_, kPadX, kCtaY, kPadX + 220.0f, kCtaY + kCtaH, Rgba(148, 156, 169));
			draw_primary_cta(ControlId::kPrimaryCta, L"Complete Setup",
				kPadX + kBodyW - 146.0f, kCtaY, kPadX + kBodyW, kCtaY + kCtaH, true);
			break;
		}

		case UiView::kFetch:
		case UiView::kInstall:
		{
			const bool is_install = (model_.view == UiView::kInstall);
			draw_text(is_install ? L"Installing plugin" : L"Downloading module",
				fmt_title_, kPadX, kTitleY, kPadX + kBodyW, kTitleY + 26.0f, Rgba(243, 244, 246));
			draw_text(is_install
				? L"Writing the verified host plugin, sealing your local credential, and starting RTSS."
				: L"Streaming and verifying the signed host plugin before requesting browser approval.",
				fmt_body_, kPadX, kDescY, kPadX + kBodyW, kDescY + 42.0f, Rgba(176, 183, 195));

			// Stage card.
			const float card_y = 192.0f;
			const float card_h = 108.0f;
			set_color(Rgba(6, 7, 10));
			rt->FillRoundedRectangle(
				D2D1::RoundedRect(D2D1::RectF(kPadX, card_y, kPadX + kBodyW, card_y + card_h), 12.0f, 12.0f), brush);
			set_color(Rgba(255, 255, 255, 0.08f));
			rt->DrawRoundedRectangle(
				D2D1::RoundedRect(D2D1::RectF(kPadX + 0.5f, card_y + 0.5f, kPadX + kBodyW - 0.5f, card_y + card_h - 0.5f), 11.5f, 11.5f),
				brush, 1.0f);

			const wchar_t* fetch_labels[3] = {
				L"Host directory & process check",
				L"Verify Ed25519 plugin manifest",
				L"Decrypt sealed plugin stream",
			};
			const wchar_t* install_labels[3] = {
				L"Quiet scanners & stop RTSS",
				L"Write signed host plugin",
				L"Seal credential & launch RTSS",
			};
			const wchar_t** labels = is_install ? install_labels : fetch_labels;
			const int pct = (int)std::lround(std::clamp(model_.progress_display, 0.0f, 1.0f) * 100.0f);

			for (int i = 0; i < 3; ++i)
			{
				const float ry = card_y + 11.0f + i * 29.0f;
				const StageState st = model_.stages[i];
				D2D1_COLOR_F row_color = (st == StageState::kActive) ? Rgba(255, 255, 255)
					: (st == StageState::kDone ? Rgba(176, 183, 195) : Rgba(110, 117, 130));
				IDWriteTextFormat* row_fmt = (st == StageState::kActive) ? fmt_label_ : fmt_small_;
				draw_text(labels[i], row_fmt, kPadX + 16.0f, ry, kPadX + kBodyW - 86.0f, ry + 26.0f, row_color);

				std::wstring tag = L"\u2014";
				D2D1_COLOR_F tag_color = Rgba(88, 95, 108);
				if (st == StageState::kDone)
				{
					tag = L"OK";
					tag_color = Rgba(52, 211, 153);
				}
				else if (st == StageState::kActive)
				{
					tag = std::to_wstring(pct) + L"%";
					tag_color = Rgba(254, 205, 211);
				}
				fmt_mono_bold_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
				draw_text(tag, fmt_mono_bold_, kPadX + kBodyW - 84.0f, ry, kPadX + kBodyW - 16.0f, ry + 26.0f, tag_color);
				fmt_mono_bold_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
			}

			// Progress track + crimson gradient fill.
			const float bar_y = 314.0f;
			const float bar_h = 6.0f;
			set_color(Rgba(23, 25, 34));
			rt->FillRoundedRectangle(
				D2D1::RoundedRect(D2D1::RectF(kPadX, bar_y, kPadX + kBodyW, bar_y + bar_h), 3.0f, 3.0f), brush);

			const float frac = std::clamp(model_.progress_display, 0.04f, 1.0f);
			const float fill_w = std::max(10.0f, kBodyW * frac);
			D2D1_GRADIENT_STOP stops[2] = {
				{ 0.0f, Rgba(185, 28, 38) },
				{ 1.0f, Rgba(244, 63, 94) },
			};
			ID2D1GradientStopCollection* gsc = nullptr;
			ID2D1LinearGradientBrush* grad = nullptr;
			if (SUCCEEDED(rt->CreateGradientStopCollection(stops, 2, &gsc)) && gsc)
			{
				rt->CreateLinearGradientBrush(
					D2D1::LinearGradientBrushProperties(D2D1::Point2F(kPadX, bar_y), D2D1::Point2F(kPadX + fill_w, bar_y)),
					gsc, &grad);
				gsc->Release();
			}
			if (grad)
			{
				rt->FillRoundedRectangle(
					D2D1::RoundedRect(D2D1::RectF(kPadX, bar_y, kPadX + fill_w, bar_y + bar_h), 3.0f, 3.0f), grad);
				grad->Release();
			}
			else
			{
				set_color(Rgba(225, 29, 44));
				rt->FillRoundedRectangle(
					D2D1::RoundedRect(D2D1::RectF(kPadX, bar_y, kPadX + fill_w, bar_y + bar_h), 3.0f, 3.0f), brush);
			}

			// Soft gradient sheen sweeping through the active progress fill.
			if (fill_w > 30.0f)
			{
				const float sx = kPadX + model_.shimmer_phase * fill_w;
				const float sl = std::max(kPadX, sx - 44.0f);
				const float sr = std::min(kPadX + fill_w, sx + 44.0f);
				if (sr > sl + 4.0f)
				{
					D2D1_GRADIENT_STOP sh_stops[3] = {
						{ 0.0f, Rgba(255, 255, 255, 0.0f) },
						{ 0.5f, Rgba(255, 255, 255, 0.28f) },
						{ 1.0f, Rgba(255, 255, 255, 0.0f) },
					};
					ID2D1GradientStopCollection* sh_gsc = nullptr;
					ID2D1LinearGradientBrush* sh_grad = nullptr;
					if (SUCCEEDED(rt->CreateGradientStopCollection(sh_stops, 3, &sh_gsc)) && sh_gsc)
					{
						rt->CreateLinearGradientBrush(
							D2D1::LinearGradientBrushProperties(D2D1::Point2F(sl, bar_y), D2D1::Point2F(sr, bar_y)),
							sh_gsc, &sh_grad);
						sh_gsc->Release();
					}
					if (sh_grad)
					{
						rt->FillRoundedRectangle(
							D2D1::RoundedRect(D2D1::RectF(sl, bar_y, sr, bar_y + bar_h), 3.0f, 3.0f), sh_grad);
						sh_grad->Release();
					}
				}
			}

			if (!model_.progress_detail.empty())
			{
				draw_text(model_.progress_detail, fmt_small_, kPadX, 326.0f, kPadX + kBodyW, 346.0f, Rgba(148, 156, 169));
			}

			// Footer.
			draw_text(is_install ? L"Atomic write \u00B7 DPAPI sealed" : L"TLS 1.3 pinned \u00B7 memory only",
				fmt_small_, kPadX, kCtaY, kPadX + 260.0f, kCtaY + kCtaH, Rgba(148, 156, 169));
			if (!is_install)
			{
				draw_mini_btn(ControlId::kCancelRight, model_.cancelling ? L"Cancelling..." : L"Cancel",
					kPadX + kBodyW - 92.0f, kCtaY + 2.0f, kPadX + kBodyW, kCtaY + 36.0f, 9.0f, !model_.cancelling);
			}
			else
			{
				fmt_small_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
				draw_text(L"Finalizing...", fmt_small_, kPadX + kBodyW - 120.0f, kCtaY, kPadX + kBodyW, kCtaY + kCtaH,
					Rgba(148, 156, 169));
				fmt_small_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
			}
			break;
		}

		case UiView::kApprove:
		{
			draw_text(L"Confirm in your browser", fmt_title_, kPadX, kTitleY, kPadX + kBodyW, kTitleY + 26.0f, Rgba(243, 244, 246));
			draw_text(L"We opened the approval page in a private window and copied this code to your clipboard. Confirm it matches:",
				fmt_body_, kPadX, kDescY, kPadX + kBodyW, kDescY + 42.0f, Rgba(176, 183, 195));

			// Hero code card.
			const float hy = 194.0f;
			const float hh = 114.0f;
			D2D1_ROUNDED_RECT hero = D2D1::RoundedRect(D2D1::RectF(kPadX, hy, kPadX + kBodyW, hy + hh), 14.0f, 14.0f);
			set_color(Rgba(5, 6, 8));
			rt->FillRoundedRectangle(hero, brush);
			{
				D2D1_GRADIENT_STOP hstops[2] = {
					{ 0.0f, Rgba(225, 29, 44, 0.08f) },
					{ 1.0f, Rgba(225, 29, 44, 0.0f) },
				};
				ID2D1GradientStopCollection* hgsc = nullptr;
				ID2D1LinearGradientBrush* hgrad = nullptr;
				if (SUCCEEDED(rt->CreateGradientStopCollection(hstops, 2, &hgsc)) && hgsc)
				{
					rt->CreateLinearGradientBrush(
						D2D1::LinearGradientBrushProperties(D2D1::Point2F(kPadX, hy), D2D1::Point2F(kPadX, hy + hh)),
						hgsc, &hgrad);
					hgsc->Release();
				}
				if (hgrad)
				{
					rt->FillRoundedRectangle(hero, hgrad);
					hgrad->Release();
				}
			}
			set_color(Rgba(225, 29, 44, 0.36f));
			rt->DrawRoundedRectangle(
				D2D1::RoundedRect(D2D1::RectF(kPadX + 0.5f, hy + 0.5f, kPadX + kBodyW - 0.5f, hy + hh - 0.5f), 13.5f, 13.5f),
				brush, 1.0f);

			const std::wstring code = model_.approval_code.empty() ? L"----" : model_.approval_code;
			IDWriteTextLayout* layout = nullptr;
			if (SUCCEEDED(dwrite_factory_->CreateTextLayout(
				code.c_str(), (UINT32)code.size(), fmt_code_hero_, kBodyW - 24.0f, 48.0f, &layout)) && layout)
			{
				IDWriteTextLayout1* layout1 = nullptr;
				if (SUCCEEDED(layout->QueryInterface(__uuidof(IDWriteTextLayout1), reinterpret_cast<void**>(&layout1))) && layout1)
				{
					DWRITE_TEXT_RANGE range{ 0, (UINT32)code.size() };
					layout1->SetCharacterSpacing(1.5f, 1.5f, 0.0f, range);
					layout1->Release();
				}
				set_color(Rgba(255, 255, 255));
				rt->DrawTextLayout(D2D1::Point2F(kPadX + 12.0f, hy + 20.0f), layout, brush);
				layout->Release();
			}

			const bool copied_flash = model_.approval_copied_until_ms != 0 &&
				GetTickCount64() < model_.approval_copied_until_ms;
			const std::wstring sub = copied_flash
				? L"Copied to clipboard \u00B7 waiting for confirmation"
				: (L"Waiting for confirmation \u00B7 expires in " + FormatCountdown(model_.approval_start_ms));
			fmt_small_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
			draw_text(sub, fmt_small_, kPadX + 12.0f, hy + 72.0f, kPadX + kBodyW - 12.0f, hy + 96.0f,
				copied_flash ? Rgba(52, 211, 153) : Rgba(176, 183, 195));

			draw_text(L"Leave this window open until setup finishes.", fmt_small_,
				kPadX, 322.0f, kPadX + kBodyW, 342.0f, Rgba(148, 156, 169));
			fmt_small_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);

			// Footer controls.
			draw_mini_btn(ControlId::kSecondaryLeft, copied_flash ? L"Copied" : L"Copy code",
				kPadX, kCtaY + 2.0f, kPadX + 90.0f, kCtaY + 36.0f, 9.0f, !model_.approval_code.empty());
			draw_mini_btn(ControlId::kApproveCancel, model_.cancelling ? L"..." : L"Cancel",
				kPadX + 98.0f, kCtaY + 2.0f, kPadX + 168.0f, kCtaY + 36.0f, 9.0f, !model_.cancelling);
			draw_primary_cta(ControlId::kPrimaryCta, L"Open Approval Page",
				kPadX + kBodyW - 172.0f, kCtaY, kPadX + kBodyW, kCtaY + kCtaH, model_.approval_has_url);
			break;
		}

		case UiView::kDone:
		{
			draw_text(L"Setup complete", fmt_title_, kPadX, kTitleY, kPadX + kBodyW, kTitleY + 26.0f, Rgba(243, 244, 246));
			draw_text(model_.rtss_started
				? L"RivaTuner Statistics Server is running in your system tray. This installer removes itself when closed."
				: L"Start RivaTuner Statistics Server from the Start menu, then press the hotkey in-game. This installer removes itself when closed.",
				fmt_body_, kPadX, kDescY, kPadX + kBodyW, kDescY + 42.0f, Rgba(176, 183, 195));

			// Emerald completion card.
			const float by = 192.0f;
			const float bh = 132.0f;
			set_color(Rgba(52, 211, 153, 0.08f));
			rt->FillRoundedRectangle(
				D2D1::RoundedRect(D2D1::RectF(kPadX, by, kPadX + kBodyW, by + bh), 14.0f, 14.0f), brush);
			set_color(Rgba(52, 211, 153, 0.28f));
			rt->DrawRoundedRectangle(
				D2D1::RoundedRect(D2D1::RectF(kPadX + 0.5f, by + 0.5f, kPadX + kBodyW - 0.5f, by + bh - 0.5f), 13.5f, 13.5f),
				brush, 1.0f);

			// Small vector checkmark circle.
			const float icx = kPadX + 23.0f;
			const float icy = by + 24.0f;
			set_color(Rgba(52, 211, 153, 0.18f));
			rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(icx, icy), 8.5f, 8.5f), brush);
			set_color(Rgba(52, 211, 153));
			rt->DrawLine(D2D1::Point2F(icx - 3.6f, icy + 0.2f), D2D1::Point2F(icx - 1.0f, icy + 2.8f), brush, 1.6f, round_cap);
			rt->DrawLine(D2D1::Point2F(icx - 1.0f, icy + 2.8f), D2D1::Point2F(icx + 4.0f, icy - 2.6f), brush, 1.6f, round_cap);

			draw_text(L"Plugin active & credential sealed", fmt_label_,
				kPadX + 38.0f, by + 13.0f, kPadX + kBodyW - 14.0f, by + 35.0f, Rgba(52, 211, 153));

			// Two hotkey tiles.
			const float ty = by + 48.0f;
			const float th = 68.0f;
			const float gap = 12.0f;
			const float tw = (kBodyW - 32.0f - gap) * 0.5f;
			const wchar_t* keys[2] = { L"Ctrl + Alt + F9", L"Ctrl + Alt + F10" };
			const wchar_t* caps[2] = { L"Load inside game", L"Instant unload" };
			for (int i = 0; i < 2; ++i)
			{
				const float tx = kPadX + 16.0f + i * (tw + gap);
				set_color(Rgba(7, 9, 12));
				rt->FillRoundedRectangle(
					D2D1::RoundedRect(D2D1::RectF(tx, ty, tx + tw, ty + th), 10.0f, 10.0f), brush);
				set_color(Rgba(255, 255, 255, 0.08f));
				rt->DrawRoundedRectangle(
					D2D1::RoundedRect(D2D1::RectF(tx + 0.5f, ty + 0.5f, tx + tw - 0.5f, ty + th - 0.5f), 9.5f, 9.5f),
					brush, 1.0f);
				draw_text(keys[i], fmt_mono_bold_, tx + 13.0f, ty + 11.0f, tx + tw - 10.0f, ty + 33.0f, Rgba(255, 255, 255));
				draw_text(caps[i], fmt_small_, tx + 13.0f, ty + 35.0f, tx + tw - 10.0f, ty + 55.0f, Rgba(176, 183, 195));
			}

			if (!model_.done_note.empty())
			{
				draw_text(model_.done_note, fmt_small_, kPadX, 330.0f, kPadX + kBodyW, 348.0f, Rgba(148, 156, 169));
			}

			// Footer.
			draw_text(L"Self-cleanup armed", fmt_small_, kPadX, kCtaY, kPadX + 200.0f, kCtaY + kCtaH, Rgba(148, 156, 169));
			draw_primary_cta(ControlId::kPrimaryCta, L"Close Window",
				kPadX + kBodyW - 138.0f, kCtaY, kPadX + kBodyW, kCtaY + kCtaH, true);
			break;
		}

		case UiView::kError:
		{
			const std::wstring heading = model_.error_title.empty() ? L"Setup could not finish" : model_.error_title;
			draw_text(heading, fmt_title_, kPadX, kTitleY, kPadX + kBodyW, kTitleY + 26.0f, Rgba(243, 244, 246));
			draw_text(model_.token_cached
				? L"Your setup code is still held in memory \u2014 you don't need to generate a new one."
				: L"Check the details below, fix the issue, and try again.",
				fmt_body_, kPadX, kDescY, kPadX + kBodyW, kDescY + 42.0f, Rgba(176, 183, 195));

			// Crimson alert card sized cleanly to wrapped message height.
			const float ay = 194.0f;
			float text_h = 60.0f;
			if (!model_.error_detail.empty())
			{
				IDWriteTextLayout* err_layout = nullptr;
				if (SUCCEEDED(dwrite_factory_->CreateTextLayout(
					model_.error_detail.c_str(), (UINT32)model_.error_detail.size(),
					fmt_body_, kBodyW - 32.0f, 120.0f, &err_layout)) && err_layout)
				{
					DWRITE_TEXT_METRICS tm{};
					err_layout->GetMetrics(&tm);
					text_h = tm.height;
					err_layout->Release();
				}
			}
			const float ah = std::clamp(std::ceil(text_h) + 32.0f, 76.0f, 130.0f);
			set_color(Rgba(225, 29, 44, 0.10f));
			rt->FillRoundedRectangle(
				D2D1::RoundedRect(D2D1::RectF(kPadX, ay, kPadX + kBodyW, ay + ah), 12.0f, 12.0f), brush);
			set_color(Rgba(225, 29, 44, 0.34f));
			rt->DrawRoundedRectangle(
				D2D1::RoundedRect(D2D1::RectF(kPadX + 0.5f, ay + 0.5f, kPadX + kBodyW - 0.5f, ay + ah - 0.5f), 11.5f, 11.5f),
				brush, 1.0f);

			draw_text(model_.error_detail, fmt_body_,
				kPadX + 16.0f, ay + 15.0f, kPadX + kBodyW - 16.0f, ay + ah - 12.0f, Rgba(254, 205, 211));

			if (model_.error_stage == ErrorStage::kInstall)
			{
				draw_text(L"Existing plugin untouched", fmt_small_,
					kPadX + 2.0f, ay + ah + 10.0f, kPadX + kBodyW, ay + ah + 28.0f, Rgba(148, 156, 169));
			}

			// Footer.
			draw_mini_btn(ControlId::kSecondaryLeft, L"Change code",
				kPadX, kCtaY + 2.0f, kPadX + 108.0f, kCtaY + 36.0f, 9.0f, true);
			draw_primary_cta(ControlId::kPrimaryCta, model_.can_retry ? L"Retry Install" : L"Back to Setup",
				kPadX + kBodyW - 144.0f, kCtaY, kPadX + kBodyW, kCtaY + kCtaH, true);
			break;
		}
		}

		// Crisp outer frame border on Win10 and offscreen renders (Win11 uses native DWM border).
		if (offscreen_frame)
		{
			if (clip_geo)
			{
				rt->PopLayer();
				clip_geo->Release();
			}
			set_color(Rgba(255, 255, 255, 0.11f));
			rt->DrawRoundedRectangle(
				D2D1::RoundedRect(D2D1::RectF(0.5f, 0.5f, width - 0.5f, height - 0.5f), 15.5f, 15.5f),
				brush, 1.0f);
		}
		else if (!win11_rounded_)
		{
			set_color(Rgba(255, 255, 255, 0.11f));
			rt->DrawRectangle(D2D1::RectF(0.5f, 0.5f, width - 0.5f, height - 0.5f), brush, 1.0f);
		}

		SafeRelease(&round_cap);
		SafeRelease(&factory);
		SafeRelease(&brush);
	}
}
