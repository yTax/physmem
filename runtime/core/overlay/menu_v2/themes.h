#pragma once
#include "imgui.h"
#include <cmath>
#include <cstdint>

namespace menu_v2::theme
{
	namespace fx
	{
		constexpr float PI = 3.14159265f;

		inline float hash01(uint32_t n)
		{
			n = (n ^ 61u) ^ (n >> 16);
			n *= 9u;
			n ^= n >> 4;
			n *= 0x27D4EB2Du;
			n ^= n >> 15;
			return float(n & 0xFFFFFFu) / 16777216.f;
		}

		inline float wrap(float v, float m)
		{
			const float r = std::fmod(v, m);
			return r < 0.f ? r + m : r;
		}

		inline ImU32 rgba(int r, int g, int b, float a)
		{
			const int ai = int(ImClamp(a, 0.f, 255.f));
			return IM_COL32(r, g, b, ai);
		}

		inline ImU32 mul_alpha(ImU32 c, float k)
		{
			const float a = float((c >> 24) & 0xFF) * ImClamp(k, 0.f, 1.f);
			return (c & 0x00FFFFFFu) | (ImU32(a) << 24);
		}

		inline ImU32 lerp(ImU32 a, ImU32 b, float t)
		{
			const float tt = ImClamp(t, 0.f, 1.f);
			const int ar = (a >>  0) & 0xFF, ag = (a >>  8) & 0xFF, ab = (a >> 16) & 0xFF, aa = (a >> 24) & 0xFF;
			const int br = (b >>  0) & 0xFF, bg = (b >>  8) & 0xFF, bb = (b >> 16) & 0xFF, ba = (b >> 24) & 0xFF;
			return IM_COL32(ar + int((br - ar) * tt), ag + int((bg - ag) * tt), ab + int((bb - ab) * tt), aa + int((ba - aa) * tt));
		}

		inline void glow(ImDrawList* dl, ImVec2 c, float r, ImU32 col, int seg = 32)
		{
			if (r <= 0.5f || ((col >> 24) & 0xFF) == 0) return;

			const ImVec2 uv   = ImGui::GetFontTexUvWhitePixel();
			const ImU32  edge = col & 0x00FFFFFFu;

			dl->PrimReserve(seg * 3, seg + 1);
			const unsigned int base = dl->_VtxCurrentIdx;
			dl->PrimWriteVtx(c, uv, col);
			for (int i = 0; i < seg; ++i)
			{
				const float a = float(i) * 2.f * PI / float(seg);
				dl->PrimWriteVtx(ImVec2(c.x + std::cos(a) * r, c.y + std::sin(a) * r), uv, edge);
			}
			for (int i = 0; i < seg; ++i)
			{
				dl->PrimWriteIdx(ImDrawIdx(base));
				dl->PrimWriteIdx(ImDrawIdx(base + 1 + i));
				dl->PrimWriteIdx(ImDrawIdx(base + 1 + (i + 1) % seg));
			}
		}
	}
}
