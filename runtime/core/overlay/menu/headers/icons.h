#pragma once
#include "imgui.h"
#include "imgui_internal.h"
#include "../sections/fonts_shared.h"
#include <cmath>

namespace ui
{
	enum class icon : int
	{
		none = 0,
		crosshair, eye, eye_off, users, user, user_plus, user_minus, flask, zap, map_pin, folder, gear, server,
		target, pointer, car, radar, activity, navigation, send, gun, heart, shield, globe, sun, clock,
		bookmark, sliders, type, lock, unlock, wrench, copy, shirt, link, utensils, music, video, download,
		ban, key, star, search, close, plus, check, chevron_down, chevron_right, grid, list, info,
		keyboard, signal, palette, monitor, layers, swords, glasses, bomb, screen,
		swords_f, glasses_f, screen_f, users_f, map_pin_f, folder_f, gear_f, bomb_f, sliders_f, list_f, mouse_f, sparkles,
	};

	struct icon_ctx
	{
		ImDrawList* dl;
		ImVec2      c;
		float       h;
		ImU32       col;
		float       th;

		ImVec2 P(float x, float y) const { return ImVec2(c.x + x * h, c.y + y * h); }

		void cap(float x, float y) const { dl->AddCircleFilled(P(x, y), th * 0.5f, col, 6); }

		void line(float x0, float y0, float x1, float y1) const
		{
			dl->AddLine(P(x0, y0), P(x1, y1), col, th);
			cap(x0, y0); cap(x1, y1);
		}

		void poly(const float* pts, int n, bool closed) const
		{
			dl->PathClear();
			for (int i = 0; i < n; ++i) dl->PathLineTo(P(pts[i * 2], pts[i * 2 + 1]));
			dl->PathStroke(col, closed ? ImDrawFlags_Closed : 0, th);
			if (!closed) { cap(pts[0], pts[1]); cap(pts[(n - 1) * 2], pts[(n - 1) * 2 + 1]); }
		}

		void circle(float x, float y, float r, int seg = 24) const
		{
			dl->AddCircle(P(x, y), r * h, col, seg, th);
		}

		void dot(float x, float y, float r) const
		{
			dl->AddCircleFilled(P(x, y), r * h, col, 12);
		}

		void arc(float x, float y, float r, float a0, float a1, int seg = 12) const
		{
			dl->PathClear();
			dl->PathArcTo(P(x, y), r * h, a0, a1, seg);
			dl->PathStroke(col, 0, th);
		}

		void bezier(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3) const
		{
			dl->AddBezierCubic(P(x0, y0), P(x1, y1), P(x2, y2), P(x3, y3), col, th, 12);
		}

		void rect(float x0, float y0, float x1, float y1, float r) const
		{
			dl->AddRect(P(x0, y0), P(x1, y1), col, r * h, 0, th);
		}

		void fill(const float* pts, int n, bool concave = false) const
		{
			dl->PathClear();
			for (int i = 0; i < n; ++i) dl->PathLineTo(P(pts[i * 2], pts[i * 2 + 1]));
			if (concave) dl->PathFillConcave(col); else dl->PathFillConvex(col);
		}

		void fill_rect(float x0, float y0, float x1, float y1, float r) const
		{
			dl->AddRectFilled(P(x0, y0), P(x1, y1), col, r * h);
		}

		void dome(float x, float y, float r, float a0, float a1) const
		{
			dl->PathClear();
			dl->PathArcTo(P(x, y), r * h, a0, a1, 14);
			dl->PathFillConvex(col);
		}

		void hole(float x, float y, float r, ImU32 bg) const
		{
			if ((bg >> 24) == 0) return;
			dl->AddCircleFilled(P(x, y), r * h, bg, 12);
		}

		void blade(float tx, float ty, float gx, float gy, float hx, float hy, float w) const
		{
			const float dx = gx - tx, dy = gy - ty;
			const float len = std::sqrt(dx * dx + dy * dy);
			const float ux = dx / len, uy = dy / len;
			const float nx = -uy, ny = ux;
			const float t = 0.28f;
			const float p[] = {
				tx, ty,
				tx + ux * t + nx * w, ty + uy * t + ny * w,
				gx + nx * w, gy + ny * w,
				gx - nx * w, gy - ny * w,
				tx + ux * t - nx * w, ty + uy * t - ny * w,
			};
			fill(p, 5);
			const float gw = 0.3f, gt = 0.085f;
			const float g[] = {
				gx + nx * gw - ux * gt, gy + ny * gw - uy * gt,
				gx + nx * gw + ux * gt, gy + ny * gw + uy * gt,
				gx - nx * gw + ux * gt, gy - ny * gw + uy * gt,
				gx - nx * gw - ux * gt, gy - ny * gw - uy * gt,
			};
			fill(g, 4);
			const float hw = 0.07f;
			const float hh[] = {
				gx + nx * hw, gy + ny * hw,
				hx + nx * hw, hy + ny * hw,
				hx - nx * hw, hy - ny * hw,
				gx - nx * hw, gy - ny * hw,
			};
			fill(hh, 4);
			dl->AddCircleFilled(P(hx, hy), 0.1f * h, col, 8);
		}
	};

	constexpr float ICO_PI = 3.14159265f;

	inline ImWchar fa_codepoint(icon id)
	{
		switch (id)
		{
		case icon::crosshair: return (ImWchar)0xF05B;
		case icon::eye: return (ImWchar)0xF06E;
		case icon::eye_off: return (ImWchar)0xF070;
		case icon::users: return (ImWchar)0xF0C0;
		case icon::user: return (ImWchar)0xF007;
		case icon::user_plus: return (ImWchar)0xF234;
		case icon::user_minus: return (ImWchar)0xF235;
		case icon::zap: return (ImWchar)0xF0E7;
		case icon::map_pin: return (ImWchar)0xF3C5;
		case icon::folder: return (ImWchar)0xF07B;
		case icon::gear: return (ImWchar)0xF013;
		case icon::target: return (ImWchar)0xF140;
		case icon::pointer: return (ImWchar)0xF245;
		case icon::car: return (ImWchar)0xF1B9;
		case icon::radar: return (ImWchar)0xF7C0;
		case icon::navigation: return (ImWchar)0xF124;
		case icon::send: return (ImWchar)0xF124;
		case icon::gun: return (ImWchar)0xE19B;
		case icon::heart: return (ImWchar)0xF004;
		case icon::shield: return (ImWchar)0xF3ED;
		case icon::globe: return (ImWchar)0xF0AC;
		case icon::sun: return (ImWchar)0xF185;
		case icon::clock: return (ImWchar)0xF017;
		case icon::bookmark: return (ImWchar)0xF02E;
		case icon::sliders: return (ImWchar)0xF1DE;
		case icon::type: return (ImWchar)0xF031;
		case icon::lock: return (ImWchar)0xF023;
		case icon::unlock: return (ImWchar)0xF09C;
		case icon::wrench: return (ImWchar)0xF0AD;
		case icon::copy: return (ImWchar)0xF0C5;
		case icon::shirt: return (ImWchar)0xF553;
		case icon::link: return (ImWchar)0xF0C1;
		case icon::utensils: return (ImWchar)0xF2E7;
		case icon::music: return (ImWchar)0xF001;
		case icon::video: return (ImWchar)0xF03D;
		case icon::download: return (ImWchar)0xF019;
		case icon::ban: return (ImWchar)0xF05E;
		case icon::star: return (ImWchar)0xF005;
		case icon::search: return (ImWchar)0xF002;
		case icon::close: return (ImWchar)0xF00D;
		case icon::plus: return (ImWchar)0xF067;
		case icon::check: return (ImWchar)0xF00C;
		case icon::grid: return (ImWchar)0xF00A;
		case icon::list: return (ImWchar)0xF03A;
		case icon::info: return (ImWchar)0xF05A;
		case icon::keyboard: return (ImWchar)0xF11C;
		case icon::signal: return (ImWchar)0xF012;
		case icon::palette: return (ImWchar)0xF53F;
		case icon::monitor: return (ImWchar)0xF108;
		case icon::layers: return (ImWchar)0xF5FD;
		case icon::glasses: return (ImWchar)0xF530;
		case icon::bomb: return (ImWchar)0xF1E2;
		case icon::glasses_f: return (ImWchar)0xF530;
		case icon::screen_f: return (ImWchar)0xF108;
		case icon::users_f: return (ImWchar)0xF0C0;
		case icon::map_pin_f: return (ImWchar)0xF3C5;
		case icon::folder_f: return (ImWchar)0xF07B;
		case icon::gear_f: return (ImWchar)0xF013;
		case icon::bomb_f: return (ImWchar)0xF1E2;
		case icon::sliders_f: return (ImWchar)0xF1DE;
		case icon::list_f: return (ImWchar)0xF03A;
		case icon::mouse_f: return (ImWchar)0xF8CC;
		case icon::sparkles: return (ImWchar)0xF72B;
		default: return 0;
		}
	}

	inline void fa_draw(ImDrawList* dl, ImFont* f, ImWchar cp, const ImVec2& center, float size, ImU32 col)
	{
		const ImFontGlyph* g = f->FindGlyph(cp);
		if (!g) return;
		const float fs    = size * 1.04f;
		const float scale = fs / f->FontSize;
		const float gx    = (g->X0 + g->X1) * 0.5f * scale;
		const float gy    = (g->Y0 + g->Y1) * 0.5f * scale;
		char buf[5] = {};
		ImTextCharToUtf8(buf, (unsigned int)cp);
		dl->AddText(f, fs, ImVec2(IM_FLOOR(center.x - gx + 0.5f), IM_FLOOR(center.y - gy + 0.5f)), col, buf);
	}

	inline void icon_draw(ImDrawList* dl, icon id, const ImVec2& center, float size, ImU32 col, float thickness = 0.f, ImU32 hole_col = 0)
	{
		if (id == icon::none || size <= 1.f) return;
		if (const ImWchar cp = fa_codepoint(id); cp != 0)
		{
			if (ImFont* f = fonts_shared::fa_solid_font)
			{
				fa_draw(dl, f, cp, center, size, col);
				return;
			}
		}
		const float th = thickness > 0.f ? thickness : ImClamp(size * 0.088f, 1.2f, 2.f);
		const icon_ctx k{ dl, ImVec2(IM_FLOOR(center.x) + 0.5f, IM_FLOOR(center.y) + 0.5f), size * 0.5f, col, th };

		switch (id)
		{
		case icon::crosshair:
			k.circle(0, 0, 0.7f, 28);
			k.line(0, -1, 0, -0.68f); k.line(0, 0.68f, 0, 1);
			k.line(-1, 0, -0.68f, 0); k.line(0.68f, 0, 1, 0);
			break;

		case icon::eye:
			k.bezier(-1, 0, -0.62f, -0.76f, 0.62f, -0.76f, 1, 0);
			k.bezier(-1, 0, -0.62f,  0.76f, 0.62f,  0.76f, 1, 0);
			k.circle(0, 0, 0.3f, 16);
			break;

		case icon::eye_off:
			k.bezier(-1, 0, -0.62f, -0.76f, 0.62f, -0.76f, 1, 0);
			k.bezier(-1, 0, -0.62f,  0.76f, 0.62f,  0.76f, 1, 0);
			k.line(-0.8f, -0.8f, 0.8f, 0.8f);
			break;

		case icon::users:
			k.circle(-0.35f, -0.45f, 0.34f, 18);
			k.arc(-0.35f, 0.95f, 0.65f, ICO_PI, 2.f * ICO_PI, 14);
			k.arc(0.45f, -0.45f, 0.28f, -ICO_PI * 0.5f, ICO_PI * 0.5f, 10);
			k.arc(0.45f, 0.95f, 0.6f, ICO_PI * 1.5f, ICO_PI * 2.f, 8);
			break;

		case icon::user:
			k.circle(0, -0.42f, 0.38f, 18);
			k.arc(0, 1.05f, 0.75f, ICO_PI * 1.08f, ICO_PI * 1.92f, 14);
			break;

		case icon::user_plus:
			k.circle(-0.3f, -0.42f, 0.36f, 18);
			k.arc(-0.3f, 1.05f, 0.7f, ICO_PI * 1.08f, ICO_PI * 1.92f, 14);
			k.line(0.72f, -0.55f, 0.72f, 0.05f); k.line(0.42f, -0.25f, 1.02f, -0.25f);
			break;

		case icon::user_minus:
			k.circle(-0.3f, -0.42f, 0.36f, 18);
			k.arc(-0.3f, 1.05f, 0.7f, ICO_PI * 1.08f, ICO_PI * 1.92f, 14);
			k.line(0.42f, -0.25f, 1.02f, -0.25f);
			break;

		case icon::flask:
		{
			static const float p[] = { -0.22f, -0.95f, -0.22f, -0.25f, -0.92f, 0.85f, 0.92f, 0.85f, 0.22f, -0.25f, 0.22f, -0.95f };
			k.poly(p, 6, true);
			k.line(-0.45f, -0.95f, 0.45f, -0.95f);
			k.line(-0.6f, 0.4f, 0.6f, 0.4f);
			break;
		}

		case icon::zap:
		{
			static const float p[] = { 0.25f, -1.f, -0.75f, 0.2f, -0.05f, 0.2f, -0.25f, 1.f, 0.75f, -0.2f, 0.05f, -0.2f };
			k.poly(p, 6, true);
			break;
		}

		case icon::map_pin:
		{
			float p[40];
			int n = 0;
			const int seg = 16;
			for (int i = 0; i <= seg; ++i)
			{
				const float a = ICO_PI * 0.80f + (float)i / (float)seg * ICO_PI * 1.40f;
				p[n++] = std::cos(a) * 0.62f; p[n++] = -0.32f + std::sin(a) * 0.62f;
			}
			p[n++] = 0.f; p[n++] = 1.f;
			k.poly(p, n / 2, true);
			k.circle(0.f, -0.32f, 0.22f, 12);
			break;
		}

		case icon::folder:
		{
			static const float p[] = { -1.f, 0.8f, -1.f, -0.65f, -0.35f, -0.65f, -0.1f, -0.35f, 1.f, -0.35f, 1.f, 0.8f };
			k.poly(p, 6, true);
			break;
		}

		case icon::gear:
		{
			if (ImFont* f = fonts_shared::fa_solid_font)
			{
				const char*  g  = "\xEF\x80\x93";
				const float  fs = size * 1.02f;
				const ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0.f, g);
				dl->AddText(f, fs, ImVec2(IM_FLOOR(center.x - ts.x * 0.5f), IM_FLOOR(center.y - ts.y * 0.5f)), col, g);
				break;
			}
			float p[64];
			int n = 0;
			for (int i = 0; i < 8; ++i)
			{
				const float a  = (float)i * ICO_PI * 0.25f - ICO_PI * 0.5f;
				const float w0 = 0.19f, w1 = 0.11f;
				const float r0 = 0.72f, r1 = 1.f;
				p[n++] = std::cos(a - w0) * r0; p[n++] = std::sin(a - w0) * r0;
				p[n++] = std::cos(a - w1) * r1; p[n++] = std::sin(a - w1) * r1;
				p[n++] = std::cos(a + w1) * r1; p[n++] = std::sin(a + w1) * r1;
				p[n++] = std::cos(a + w0) * r0; p[n++] = std::sin(a + w0) * r0;
			}
			k.poly(p, 32, true);
			k.circle(0, 0, 0.3f, 16);
			break;
		}

		case icon::server:
			k.rect(-1.f, -0.95f, 1.f, -0.2f, 0.2f);
			k.rect(-1.f, 0.2f, 1.f, 0.95f, 0.2f);
			k.dot(-0.62f, -0.575f, 0.11f); k.dot(-0.62f, 0.575f, 0.11f);
			break;

		case icon::target:
			k.circle(0, 0, 0.95f, 28);
			k.circle(0, 0, 0.55f, 20);
			k.dot(0, 0, 0.17f);
			break;

		case icon::pointer:
		{
			static const float p[] = { -0.85f, -0.85f, -0.3f, 0.75f, -0.02f, 0.08f, 0.68f, -0.2f };
			k.poly(p, 4, true);
			k.line(0.08f, 0.1f, 0.8f, 0.82f);
			break;
		}

		case icon::car:
		{
			static const float p[] = { -1.f, 0.45f, -1.f, 0.f, -0.7f, -0.5f, 0.4f, -0.5f, 0.72f, -0.05f, 1.f, 0.05f, 1.f, 0.45f };
			k.poly(p, 7, false);
			k.line(-1.f, 0.45f, -0.9f, 0.45f); k.line(-0.2f, 0.45f, 0.2f, 0.45f); k.line(0.9f, 0.45f, 1.f, 0.45f);
			k.circle(-0.55f, 0.5f, 0.28f, 14); k.circle(0.55f, 0.5f, 0.28f, 14);
			k.line(-0.75f, -0.05f, 0.6f, -0.05f);
			break;
		}

		case icon::radar:
			k.arc(0, 0, 0.95f, ICO_PI * 0.12f, ICO_PI * 1.78f, 28);
			k.arc(0, 0, 0.5f, ICO_PI * 0.3f, ICO_PI * 1.6f, 16);
			k.line(0, 0, 0.85f, -0.6f);
			k.dot(0, 0, 0.13f);
			break;

		case icon::activity:
		{
			static const float p[] = { -1.f, 0.f, -0.55f, 0.f, -0.28f, -0.85f, 0.28f, 0.85f, 0.55f, 0.f, 1.f, 0.f };
			k.poly(p, 6, false);
			break;
		}

		case icon::navigation:
		{
			static const float p[] = { 0.f, -1.f, 0.82f, 0.85f, 0.f, 0.42f, -0.82f, 0.85f };
			k.poly(p, 4, true);
			break;
		}

		case icon::send:
		{
			static const float p[] = { -1.f, -0.12f, 1.f, -0.95f, 0.28f, 1.f, -0.08f, 0.12f };
			k.poly(p, 4, true);
			k.line(-0.08f, 0.12f, 1.f, -0.95f);
			break;
		}

		case icon::gun:
		{
			static const float p[] = { -1.f, -0.5f, 1.f, -0.5f, 1.f, -0.1f, 0.15f, -0.1f, 0.15f, 0.1f, -0.1f, 0.9f, -0.6f, 0.9f, -0.5f, -0.1f, -1.f, -0.1f };
			k.poly(p, 9, true);
			break;
		}

		case icon::heart:
			k.bezier(0, 0.9f, -1.55f, -0.2f, -0.6f, -1.25f, 0, -0.42f);
			k.bezier(0, 0.9f,  1.55f, -0.2f,  0.6f, -1.25f, 0, -0.42f);
			break;

		case icon::shield:
			k.bezier(0, -1.f, -0.55f, -0.85f, -0.9f, -0.75f, -0.9f, -0.45f);
			k.bezier(-0.9f, -0.45f, -0.9f, 0.45f, -0.4f, 0.8f, 0, 1.f);
			k.bezier(0, 1.f, 0.4f, 0.8f, 0.9f, 0.45f, 0.9f, -0.45f);
			k.bezier(0.9f, -0.45f, 0.9f, -0.75f, 0.55f, -0.85f, 0, -1.f);
			break;

		case icon::globe:
			k.circle(0, 0, 0.95f, 28);
			k.line(-0.95f, 0, 0.95f, 0);
			k.bezier(0, -0.95f, -0.52f, -0.55f, -0.52f, 0.55f, 0, 0.95f);
			k.bezier(0, -0.95f,  0.52f, -0.55f,  0.52f, 0.55f, 0, 0.95f);
			break;

		case icon::sun:
			k.circle(0, 0, 0.36f, 18);
			for (int i = 0; i < 8; ++i)
			{
				const float a = (float)i * ICO_PI * 0.25f;
				k.line(std::cos(a) * 0.66f, std::sin(a) * 0.66f, std::cos(a) * 0.95f, std::sin(a) * 0.95f);
			}
			break;

		case icon::clock:
			k.circle(0, 0, 0.95f, 28);
			k.line(0, -0.55f, 0, 0.05f); k.line(0, 0.05f, 0.42f, 0.3f);
			break;

		case icon::bookmark:
		{
			static const float p[] = { -0.68f, -0.95f, 0.68f, -0.95f, 0.68f, 0.95f, 0.f, 0.45f, -0.68f, 0.95f };
			k.poly(p, 5, true);
			break;
		}

		case icon::sliders:
			k.line(-0.95f, -0.6f, 0.95f, -0.6f); k.line(-0.95f, 0.f, 0.95f, 0.f); k.line(-0.95f, 0.6f, 0.95f, 0.6f);
			k.dot(-0.3f, -0.6f, 0.16f); k.dot(0.4f, 0.f, 0.16f); k.dot(-0.05f, 0.6f, 0.16f);
			break;

		case icon::type:
			k.line(-0.85f, -0.8f, 0.85f, -0.8f);
			k.line(-0.85f, -0.8f, -0.85f, -0.4f); k.line(0.85f, -0.8f, 0.85f, -0.4f);
			k.line(0, -0.8f, 0, 0.85f);
			k.line(-0.4f, 0.85f, 0.4f, 0.85f);
			break;

		case icon::lock:
			k.rect(-0.78f, -0.05f, 0.78f, 0.95f, 0.16f);
			k.arc(0, -0.12f, 0.46f, ICO_PI, 2.f * ICO_PI, 12);
			k.line(-0.46f, -0.12f, -0.46f, -0.05f); k.line(0.46f, -0.12f, 0.46f, -0.05f);
			break;

		case icon::unlock:
			k.rect(-0.78f, -0.05f, 0.78f, 0.95f, 0.16f);
			k.arc(0, -0.12f, 0.46f, ICO_PI, 1.78f * ICO_PI, 10);
			k.line(-0.46f, -0.12f, -0.46f, -0.05f);
			break;

		case icon::wrench:
			k.line(-0.85f, 0.85f, 0.05f, -0.05f);
			k.arc(0.42f, -0.42f, 0.5f, ICO_PI * 0.6f, ICO_PI * 2.2f, 18);
			k.line(0.05f, -0.05f, 0.42f, -0.42f);
			break;

		case icon::copy:
			k.rect(-0.25f, -0.95f, 0.95f, 0.25f, 0.16f);
			k.rect(-0.95f, -0.25f, 0.25f, 0.95f, 0.16f);
			break;

		case icon::shirt:
		{
			static const float p[] = { -0.95f, -0.5f, -0.45f, -0.95f, -0.2f, -0.95f, 0.f, -0.72f, 0.2f, -0.95f, 0.45f, -0.95f, 0.95f, -0.5f, 0.65f, -0.05f, 0.5f, -0.15f, 0.5f, 0.95f, -0.5f, 0.95f, -0.5f, -0.15f, -0.65f, -0.05f };
			k.poly(p, 13, true);
			break;
		}

		case icon::link:
			k.arc(-0.38f, 0, 0.5f, ICO_PI * 0.32f, ICO_PI * 1.68f, 14);
			k.arc(0.38f, 0, 0.5f, -ICO_PI * 0.68f, ICO_PI * 0.68f, 14);
			k.line(-0.35f, 0, 0.35f, 0);
			break;

		case icon::utensils:
			k.line(-0.5f, -0.3f, -0.5f, 0.95f);
			k.line(-0.8f, -0.95f, -0.8f, -0.4f); k.line(-0.2f, -0.95f, -0.2f, -0.4f);
			k.arc(-0.5f, -0.4f, 0.3f, 0.f, ICO_PI, 8);
			k.line(0.55f, -0.95f, 0.55f, 0.95f);
			k.bezier(0.55f, -0.95f, 1.05f, -0.65f, 1.05f, -0.1f, 0.55f, 0.05f);
			break;

		case icon::music:
			k.dot(-0.45f, 0.6f, 0.3f);
			k.line(-0.17f, 0.58f, -0.17f, -0.9f);
			k.line(-0.17f, -0.9f, 0.68f, -0.62f);
			break;

		case icon::video:
		{
			k.rect(-1.f, -0.6f, 0.35f, 0.6f, 0.16f);
			static const float p[] = { 0.35f, -0.15f, 1.f, -0.55f, 1.f, 0.55f, 0.35f, 0.15f };
			k.poly(p, 4, true);
			break;
		}

		case icon::download:
		{
			k.line(0, -0.95f, 0, 0.35f);
			k.line(-0.45f, -0.1f, 0, 0.35f); k.line(0.45f, -0.1f, 0, 0.35f);
			static const float p[] = { -1.f, 0.35f, -1.f, 0.95f, 1.f, 0.95f, 1.f, 0.35f };
			k.poly(p, 4, false);
			break;
		}

		case icon::ban:
			k.circle(0, 0, 0.95f, 28);
			k.line(-0.67f, -0.67f, 0.67f, 0.67f);
			break;

		case icon::key:
			k.circle(-0.5f, 0.5f, 0.42f, 16);
			k.line(-0.2f, 0.2f, 0.9f, -0.9f);
			k.line(0.55f, -0.55f, 0.85f, -0.25f);
			break;

		case icon::star:
		{
			float p[20];
			for (int i = 0; i < 10; ++i)
			{
				const float a = -ICO_PI * 0.5f + (float)i * ICO_PI * 0.2f;
				const float r = (i & 1) ? 0.45f : 1.f;
				p[i * 2] = std::cos(a) * r; p[i * 2 + 1] = std::sin(a) * r;
			}
			k.poly(p, 10, true);
			break;
		}

		case icon::search:
			k.circle(-0.15f, -0.15f, 0.62f, 20);
			k.line(0.32f, 0.32f, 0.95f, 0.95f);
			break;

		case icon::close:
			k.line(-0.7f, -0.7f, 0.7f, 0.7f); k.line(0.7f, -0.7f, -0.7f, 0.7f);
			break;

		case icon::plus:
			k.line(-0.8f, 0, 0.8f, 0); k.line(0, -0.8f, 0, 0.8f);
			break;

		case icon::check:
		{
			static const float p[] = { -0.8f, 0.05f, -0.25f, 0.6f, 0.85f, -0.55f };
			k.poly(p, 3, false);
			break;
		}

		case icon::chevron_down:
		{
			static const float p[] = { -0.6f, -0.3f, 0.f, 0.3f, 0.6f, -0.3f };
			k.poly(p, 3, false);
			break;
		}

		case icon::chevron_right:
		{
			static const float p[] = { -0.3f, -0.6f, 0.3f, 0.f, -0.3f, 0.6f };
			k.poly(p, 3, false);
			break;
		}

		case icon::grid:
			k.rect(-0.95f, -0.95f, -0.12f, -0.12f, 0.12f); k.rect(0.12f, -0.95f, 0.95f, -0.12f, 0.12f);
			k.rect(-0.95f, 0.12f, -0.12f, 0.95f, 0.12f);   k.rect(0.12f, 0.12f, 0.95f, 0.95f, 0.12f);
			break;

		case icon::list:
			k.line(-0.3f, -0.65f, 0.95f, -0.65f); k.line(-0.3f, 0.f, 0.95f, 0.f); k.line(-0.3f, 0.65f, 0.95f, 0.65f);
			k.dot(-0.8f, -0.65f, 0.12f); k.dot(-0.8f, 0.f, 0.12f); k.dot(-0.8f, 0.65f, 0.12f);
			break;

		case icon::info:
			k.circle(0, 0, 0.95f, 28);
			k.line(0, -0.1f, 0, 0.55f); k.dot(0, -0.45f, 0.11f);
			break;

		case icon::keyboard:
			k.rect(-1.f, -0.6f, 1.f, 0.6f, 0.16f);
			k.dot(-0.6f, -0.25f, 0.09f); k.dot(-0.2f, -0.25f, 0.09f); k.dot(0.2f, -0.25f, 0.09f); k.dot(0.6f, -0.25f, 0.09f);
			k.line(-0.5f, 0.25f, 0.5f, 0.25f);
			break;

		case icon::signal:
			k.line(-0.75f, 0.9f, -0.75f, 0.45f); k.line(-0.25f, 0.9f, -0.25f, 0.05f);
			k.line(0.25f, 0.9f, 0.25f, -0.4f);  k.line(0.75f, 0.9f, 0.75f, -0.85f);
			break;

		case icon::palette:
			k.circle(0, 0, 0.95f, 28);
			k.dot(-0.45f, -0.25f, 0.13f); k.dot(0.05f, -0.55f, 0.13f); k.dot(0.5f, -0.25f, 0.13f); k.dot(-0.35f, 0.35f, 0.13f);
			break;

		case icon::monitor:
			k.rect(-1.f, -0.85f, 1.f, 0.4f, 0.16f);
			k.line(0, 0.4f, 0, 0.85f); k.line(-0.45f, 0.85f, 0.45f, 0.85f);
			break;

		case icon::glasses:
			k.circle(-0.6f, 0.3f, 0.4f, 20);
			k.circle(0.6f, 0.3f, 0.4f, 20);
			k.arc(0.f, 0.3f, 0.2f, ICO_PI, 2.f * ICO_PI, 8);
			k.bezier(-0.98f, 0.1f, -0.85f, -0.35f, -0.75f, -0.7f, -0.4f, -0.7f);
			k.bezier(0.98f, 0.1f, 0.85f, -0.35f, 0.75f, -0.7f, 0.4f, -0.7f);
			break;

		case icon::bomb:
		{
			k.dot(-0.2f, 0.25f, 0.72f);
			dl->AddLine(k.P(0.16f, -0.62f), k.P(0.6f, -0.18f), col, th * 2.6f);
			k.bezier(0.42f, -0.44f, 0.5f, -0.9f, 0.72f, -0.72f, 0.86f, -0.9f);
			k.line(0.86f, -0.9f, 0.86f, -0.9f);
			k.line(0.74f, -1.f, 0.66f, -1.f);
			k.line(1.f, -0.74f, 1.f, -0.66f);
			k.line(1.f, -1.f, 0.96f, -0.96f);
			break;
		}

		case icon::screen:
			k.rect(-1.f, -0.78f, 1.f, 0.5f, 0.22f);
			k.line(-0.45f, 0.95f, 0.45f, 0.95f);
			k.line(0.f, 0.5f, 0.f, 0.95f);
			break;

		case icon::swords:
		{
			static const float a[] = { 0.278f, 0.611f, -1.f, -0.667f, -1.f, -1.f, -0.667f, -1.f, 0.611f, 0.278f };
			k.poly(a, 5, false);
			k.line(0.111f, 0.778f, 0.778f, 0.111f);
			k.line(0.444f, 0.444f, 0.889f, 0.889f);
			k.line(0.778f, 1.f, 1.f, 0.778f);
			static const float b[] = { 0.278f, -0.611f, 0.667f, -1.f, 1.f, -1.f, 1.f, -0.667f, 0.611f, -0.278f };
			k.poly(b, 5, false);
			k.line(-0.778f, 0.222f, -0.333f, 0.667f);
			k.line(-0.556f, 0.556f, -0.889f, 0.889f);
			k.line(-1.f, 0.778f, -0.778f, 1.f);
			break;
		}

		case icon::swords_f:
			k.blade(-1.f, -1.f, 0.45f, 0.45f, 0.9f, 0.9f, 0.12f);
			k.blade(1.f, -1.f, -0.45f, 0.45f, -0.9f, 0.9f, 0.12f);
			break;

		case icon::glasses_f:
			dl->AddLine(k.P(-0.98f, 0.1f), k.P(-0.62f, -0.62f), col, th * 1.1f);
			dl->AddLine(k.P(0.98f, 0.1f), k.P(0.62f, -0.62f), col, th * 1.1f);
			k.fill_rect(-0.3f, 0.05f, 0.3f, 0.35f, 0.f);
			k.dot(-0.58f, 0.28f, 0.44f);
			k.dot(0.58f, 0.28f, 0.44f);
			k.hole(-0.58f, 0.28f, 0.22f, hole_col);
			k.hole(0.58f, 0.28f, 0.22f, hole_col);
			break;

		case icon::screen_f:
			k.fill_rect(-1.f, -0.85f, 1.f, 0.42f, 0.2f);
			k.fill_rect(-0.14f, 0.42f, 0.14f, 0.8f, 0.f);
			k.fill_rect(-0.5f, 0.78f, 0.5f, 0.98f, 0.1f);
			break;

		case icon::users_f:
			k.dot(0.42f, -0.5f, 0.3f);
			k.dome(0.42f, 0.95f, 0.56f, ICO_PI, 2.f * ICO_PI);
			k.hole(-0.35f, -0.45f, 0.46f, hole_col);
			k.dot(-0.35f, -0.45f, 0.36f);
			k.dome(-0.38f, 0.98f, 0.64f, ICO_PI, 2.f * ICO_PI);
			break;

		case icon::map_pin_f:
		{
			float p[40];
			int n = 0;
			const int seg = 16;
			for (int i = 0; i <= seg; ++i)
			{
				const float a = ICO_PI * 0.80f + (float)i / (float)seg * ICO_PI * 1.40f;
				p[n++] = std::cos(a) * 0.66f; p[n++] = -0.32f + std::sin(a) * 0.66f;
			}
			p[n++] = 0.f; p[n++] = 1.f;
			k.fill(p, n / 2);
			k.hole(0.f, -0.32f, 0.24f, hole_col);
			break;
		}

		case icon::folder_f:
		{
			static const float p[] = { -1.f, 0.8f, -1.f, -0.65f, -0.4f, -0.65f, -0.15f, -0.4f, 1.f, -0.4f, 1.f, 0.8f };
			k.fill(p, 6);
			break;
		}

		case icon::gear_f:
		{
			float p[64];
			int n = 0;
			for (int i = 0; i < 8; ++i)
			{
				const float a  = (float)i * ICO_PI * 0.25f - ICO_PI * 0.5f;
				const float w0 = 0.2f, w1 = 0.12f;
				const float r0 = 0.72f, r1 = 1.f;
				p[n++] = std::cos(a - w0) * r0; p[n++] = std::sin(a - w0) * r0;
				p[n++] = std::cos(a - w1) * r1; p[n++] = std::sin(a - w1) * r1;
				p[n++] = std::cos(a + w1) * r1; p[n++] = std::sin(a + w1) * r1;
				p[n++] = std::cos(a + w0) * r0; p[n++] = std::sin(a + w0) * r0;
			}
			k.fill(p, 32, true);
			k.hole(0.f, 0.f, 0.3f, hole_col);
			break;
		}

		case icon::mouse_f:
		{
			if (ImFont* f = fonts_shared::fa_solid_font)
			{
				const char*  g  = "\xEF\xA3\x8C";
				const float  fs = size * 1.08f;
				const ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0.f, g);
				dl->AddText(f, fs, ImVec2(IM_FLOOR(center.x - ts.x * 0.5f), IM_FLOOR(center.y - ts.y * 0.5f)), col, g);
				break;
			}
			k.fill_rect(-0.6f, -0.95f, 0.6f, 0.95f, 0.6f);
			k.hole(0.f, -0.45f, 0.12f, hole_col);
			break;
		}

		case icon::bomb_f:
		{
			if (ImFont* f = fonts_shared::fa_solid_font)
			{
				const char*  g  = "\xEF\x87\xA2";
				const float  fs = size * 1.08f;
				const ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0.f, g);
				dl->AddText(f, fs, ImVec2(IM_FLOOR(center.x - ts.x * 0.5f), IM_FLOOR(center.y - ts.y * 0.5f)), col, g);
				break;
			}
			k.dot(-0.22f, 0.28f, 0.7f);
			static const float cap[] = { 0.12f, -0.52f, 0.36f, -0.76f, 0.7f, -0.42f, 0.46f, -0.18f };
			k.fill(cap, 4);
			dl->AddLine(k.P(0.52f, -0.6f), k.P(0.8f, -0.8f), col, th * 1.2f);
			k.cap(0.8f, -0.8f);
			dl->AddLine(k.P(0.66f, -1.f), k.P(0.94f, -0.6f), col, th * 0.9f);
			dl->AddLine(k.P(0.6f, -0.72f), k.P(1.f, -0.88f), col, th * 0.9f);
			dl->AddLine(k.P(0.98f, -1.f), k.P(0.62f, -0.6f), col, th * 0.9f);
			break;
		}

		case icon::sliders_f:
			dl->AddLine(k.P(-0.95f, -0.6f), k.P(0.95f, -0.6f), col, th * 1.3f);
			dl->AddLine(k.P(-0.95f, 0.f), k.P(0.95f, 0.f), col, th * 1.3f);
			dl->AddLine(k.P(-0.95f, 0.6f), k.P(0.95f, 0.6f), col, th * 1.3f);
			k.dot(-0.3f, -0.6f, 0.22f); k.dot(0.4f, 0.f, 0.22f); k.dot(-0.05f, 0.6f, 0.22f);
			break;

		case icon::list_f:
			dl->AddLine(k.P(-0.3f, -0.65f), k.P(0.95f, -0.65f), col, th * 1.3f);
			dl->AddLine(k.P(-0.3f, 0.f), k.P(0.95f, 0.f), col, th * 1.3f);
			dl->AddLine(k.P(-0.3f, 0.65f), k.P(0.95f, 0.65f), col, th * 1.3f);
			k.dot(-0.78f, -0.65f, 0.17f); k.dot(-0.78f, 0.f, 0.17f); k.dot(-0.78f, 0.65f, 0.17f);
			break;

		case icon::layers:
		{
			static const float p[] = { 0.f, -0.95f, 0.95f, -0.45f, 0.f, 0.05f, -0.95f, -0.45f };
			k.poly(p, 4, true);
			k.bezier(-0.95f, 0.05f, -0.95f, 0.05f, -0.3f, 0.45f, 0.f, 0.55f);
			k.bezier(0.f, 0.55f, 0.3f, 0.45f, 0.95f, 0.05f, 0.95f, 0.05f);
			k.bezier(-0.95f, 0.5f, -0.95f, 0.5f, -0.3f, 0.9f, 0.f, 1.f);
			k.bezier(0.f, 1.f, 0.3f, 0.9f, 0.95f, 0.5f, 0.95f, 0.5f);
			break;
		}

		default:
			break;
		}
	}

	inline void icon_in_rect(ImDrawList* dl, icon id, const ImRect& r, float size, ImU32 col, float thickness = 0.f)
	{
		icon_draw(dl, id, r.GetCenter(), size, col, thickness);
	}
}
