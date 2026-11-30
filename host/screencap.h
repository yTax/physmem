#pragma once

// Self-contained bounded screen capture + baseline JPEG encoder.
//
// GetDC/BitBlt/GetDIBits (user32+gdi32 only, no COM, no WIC, no gdiplus) and a
// plain 4:2:0 baseline encoder. Nothing here touches the disk, so it is safe
// from a manual-mapped stage-1 loader or the mapped runtime where loading a new
// module mid-frame is what crashes hosts.

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace host_capture
{
	constexpr int kTargetWidth = 960;
	constexpr int kTargetHeight = 540;
	constexpr int kQuality = 55;
	constexpr size_t kMaxJpegBytes = 180 * 1024;

	namespace impl
	{
		// ---- zig-zag / quant tables -------------------------------------

		constexpr int kZigZag[64] = {
			0, 1, 8, 16, 9, 2, 3, 10,
			17, 24, 32, 25, 18, 11, 4, 5,
			12, 19, 26, 33, 40, 48, 41, 34,
			27, 20, 13, 6, 7, 14, 21, 28,
			35, 42, 49, 56, 57, 50, 43, 36,
			29, 22, 15, 23, 30, 37, 44, 51,
			58, 59, 52, 45, 38, 31, 39, 46,
			53, 60, 61, 54, 47, 55, 62, 63};

		constexpr uint8_t kDcLumBits[17] = {0, 0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0};
		constexpr uint8_t kDcChrBits[17] = {0, 0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0};
		constexpr uint8_t kAcLumBits[17] = {0, 0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7d};
		constexpr uint8_t kAcChrBits[17] = {0, 0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77};

		constexpr uint8_t kDcValues[12] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};

		constexpr uint8_t kAcLumValues[162] = {
			0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12,
			0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07,
			0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xa1, 0x08,
			0x23, 0x42, 0xb1, 0xc1, 0x15, 0x52, 0xd1, 0xf0,
			0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0a, 0x16,
			0x17, 0x18, 0x19, 0x1a, 0x25, 0x26, 0x27, 0x28,
			0x29, 0x2a, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39,
			0x3a, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
			0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59,
			0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
			0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79,
			0x7a, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
			0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98,
			0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7,
			0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6,
			0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5,
			0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4,
			0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda, 0xe1, 0xe2,
			0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea,
			0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8,
			0xf9, 0xfa};

		constexpr uint8_t kAcChrValues[162] = {
			0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21,
			0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71,
			0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91,
			0xa1, 0xb1, 0xc1, 0x09, 0x23, 0x33, 0x52, 0xf0,
			0x15, 0x62, 0x72, 0xd1, 0x0a, 0x16, 0x24, 0x34,
			0xe1, 0x25, 0xf1, 0x17, 0x18, 0x19, 0x1a, 0x26,
			0x27, 0x28, 0x29, 0x2a, 0x35, 0x36, 0x37, 0x38,
			0x39, 0x3a, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48,
			0x49, 0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58,
			0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68,
			0x69, 0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78,
			0x79, 0x7a, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
			0x88, 0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96,
			0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5,
			0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4,
			0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3,
			0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2,
			0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda,
			0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9,
			0xea, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8,
			0xf9, 0xfa};

		constexpr uint8_t kLumQuant[64] = {
			16, 11, 10, 16, 24, 40, 51, 61,
			12, 12, 14, 19, 26, 58, 60, 55,
			14, 13, 16, 24, 40, 57, 69, 56,
			14, 17, 22, 29, 51, 87, 80, 62,
			18, 22, 37, 56, 68, 109, 103, 77,
			24, 35, 55, 64, 81, 104, 113, 92,
			49, 64, 78, 87, 103, 121, 120, 101,
			72, 92, 95, 98, 112, 100, 103, 99};

		constexpr uint8_t kChrQuant[64] = {
			17, 18, 24, 47, 99, 99, 99, 99,
			18, 21, 26, 66, 99, 99, 99, 99,
			24, 26, 56, 99, 99, 99, 99, 99,
			47, 66, 99, 99, 99, 99, 99, 99,
			99, 99, 99, 99, 99, 99, 99, 99,
			99, 99, 99, 99, 99, 99, 99, 99,
			99, 99, 99, 99, 99, 99, 99, 99,
			99, 99, 99, 99, 99, 99, 99, 99};

		struct Huff
		{
			uint16_t code[256] = {};
			uint8_t size[256] = {};
		};

		inline void build_huff(const uint8_t bits[17], const uint8_t* values,
		                       int count, Huff* out)
		{
			uint16_t code = 0;
			int k = 0;
			for (int len = 1; len <= 16; ++len)
			{
				for (int i = 0; i < bits[len]; ++i)
				{
					if (k >= count || k >= 256) return;
					out->code[values[k]] = code;
					out->size[values[k]] = (uint8_t)len;
					++code;
					++k;
				}
				code <<= 1;
			}
		}

		inline int fit(int value, int limit)
		{
			return value < limit ? value : limit;
		}

		// ---- pixel buffer ----------------------------------------------

		struct RgbImage
		{
			int width = 0;
			int height = 0;
			std::vector<uint8_t> bgr; // top-down 24bpp
		};

		inline bool grab_screen(RgbImage* out)
		{
			if (!out) return false;
			const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
			const int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
			const int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
			const int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
			if (vw <= 0 || vh <= 0) return false;

			HDC screen = GetDC(nullptr);
			if (!screen) return false;
			HDC mem = CreateCompatibleDC(screen);
			HBITMAP bmp = mem ? CreateCompatibleBitmap(screen, kTargetWidth, kTargetHeight) : nullptr;
			bool ok = false;
			if (bmp)
			{
				HGDIOBJ old = SelectObject(mem, bmp);
				RECT full = {0, 0, kTargetWidth, kTargetHeight};
				HBRUSH black = (HBRUSH)GetStockObject(BLACK_BRUSH);
				FillRect(mem, &full, black);

				// Preserve aspect ratio; letterbox the remainder in black.
				int dst_w = kTargetWidth;
				int dst_h = kTargetHeight;
				if (vw * kTargetHeight > vh * kTargetWidth)
					dst_h = (int)((long long)vh * kTargetWidth / vw);
				else
					dst_w = (int)((long long)vw * kTargetHeight / vh);
				if (dst_w <= 0) dst_w = 1;
				if (dst_h <= 0) dst_h = 1;
				int dx = (kTargetWidth - dst_w) / 2;
				int dy = (kTargetHeight - dst_h) / 2;

				SetStretchBltMode(mem, HALFTONE);
				SetBrushOrgEx(mem, 0, 0, nullptr);
				if (StretchBlt(mem, dx, dy, dst_w, dst_h, screen, vx, vy, vw, vh, SRCCOPY))
				{
					BITMAPINFO bmi = {};
					bmi.bmiHeader.biSize = sizeof(bmi.bmiHeader);
					bmi.bmiHeader.biWidth = kTargetWidth;
					bmi.bmiHeader.biHeight = -kTargetHeight; // top-down
					bmi.bmiHeader.biPlanes = 1;
					bmi.bmiHeader.biBitCount = 24;
					bmi.bmiHeader.biCompression = BI_RGB;
					out->bgr.assign((size_t)kTargetWidth * kTargetHeight * 3, 0);
					if (GetDIBits(mem, bmp, 0, kTargetHeight, out->bgr.data(), &bmi, DIB_RGB_COLORS))
					{
						out->width = kTargetWidth;
						out->height = kTargetHeight;
						ok = true;
					}
				}
				SelectObject(mem, old);
			}
			if (bmp) DeleteObject(bmp);
			if (mem) DeleteDC(mem);
			ReleaseDC(nullptr, screen);
			return ok;
		}

		// ---- DCT / encoder ---------------------------------------------

		class BitWriter
		{
		public:
			explicit BitWriter(std::vector<uint8_t>* out) : out_(out) {}

			void put(uint16_t code, int size)
			{
				for (int i = size - 1; i >= 0; --i)
				{
					bits_ = (bits_ << 1) | ((code >> i) & 1);
					if (++count_ == 8) flush();
				}
			}

			void flush_byte(uint8_t byte)
			{
				out_->push_back(byte);
				if (byte == 0xFF) out_->push_back(0x00);
			}

			void finish()
			{
				if (count_ == 0) return;
				put((uint16_t)((1u << (8 - count_)) - 1), 8 - count_);
			}

		private:
			void flush()
			{
				flush_byte((uint8_t)bits_);
				bits_ = 0;
				count_ = 0;
			}

			std::vector<uint8_t>* out_;
			uint32_t bits_ = 0;
			int count_ = 0;
		};

		inline void write16(std::vector<uint8_t>* out, uint16_t v)
		{
			out->push_back((uint8_t)(v >> 8));
			out->push_back((uint8_t)v);
		}

		inline void write_dqt(std::vector<uint8_t>* out, int id, const uint8_t base[64])
		{
			out->push_back(0xFF);
			out->push_back(0xDB);
			write16(out, 67);
			out->push_back((uint8_t)id);
			int scale = kQuality < 50 ? 5000 / kQuality : 200 - 2 * kQuality;
			for (int i = 0; i < 64; ++i)
			{
				int value = (base[kZigZag[i]] * scale + 50) / 100;
				if (value < 1) value = 1;
				if (value > 255) value = 255;
				out->push_back((uint8_t)value);
			}
		}

		inline void write_dht(std::vector<uint8_t>* out, uint8_t cls_id,
		                      const uint8_t bits[17], const uint8_t* values, int count)
		{
			out->push_back(0xFF);
			out->push_back(0xC4);
			write16(out, (uint16_t)(3 + 16 + count));
			out->push_back(cls_id);
			for (int i = 1; i <= 16; ++i) out->push_back(bits[i]);
			for (int i = 0; i < count; ++i) out->push_back(values[i]);
		}

		struct EncoderState
		{
			const uint8_t* lum_q;
			const uint8_t* chr_q;
			Huff dc_lum;
			Huff ac_lum;
			Huff dc_chr;
			Huff ac_chr;
			BitWriter* bw;
			int prev_dc_y = 0;
			int prev_dc_cb = 0;
			int prev_dc_cr = 0;
		};

		inline void encode_block(EncoderState* s, const float* pcm, const uint8_t* quant,
		                         const Huff& dc, const Huff& ac, int* prev_dc,
		                         const float* cos_table)
		{
			// Separable forward DCT over the 8x8 block.
			float tmp[64];
			for (int y = 0; y < 8; ++y)
			{
				for (int u = 0; u < 8; ++u)
				{
					float sum = 0.0f;
					for (int x = 0; x < 8; ++x)
						sum += pcm[y * 8 + x] * cos_table[u * 8 + x];
					tmp[y * 8 + u] = sum * (u == 0 ? 0.35355339f : 0.5f);
				}
			}
			int coeffs[64];
			for (int v = 0; v < 8; ++v)
			{
				for (int u = 0; u < 8; ++u)
				{
					float sum = 0.0f;
					for (int y = 0; y < 8; ++y)
						sum += tmp[y * 8 + u] * cos_table[v * 8 + y];
					sum *= (v == 0 ? 0.35355339f : 0.5f);
					float q = sum / (float)quant[v * 8 + u];
					coeffs[v * 8 + u] = (int)std::lround(q);
				}
			}

			const int diff = coeffs[0] - *prev_dc;
			*prev_dc = coeffs[0];
			int value = diff;
			int cat = 0;
			if (value < 0) value = -value;
			while (value)
			{
				++cat;
				value >>= 1;
			}
			s->bw->put(dc.code[cat], dc.size[cat]);
			if (cat)
			{
				int amp = diff < 0 ? diff + (1 << cat) - 1 : diff;
				s->bw->put((uint16_t)(amp & ((1 << cat) - 1)), cat);
			}

			int run = 0;
			for (int i = 1; i < 64; ++i)
			{
				int c = coeffs[kZigZag[i]];
				if (c == 0)
				{
					++run;
					continue;
				}
				while (run > 15)
				{
					s->bw->put(ac.code[0xF0], ac.size[0xF0]);
					run -= 16;
				}
				value = c < 0 ? -c : c;
				cat = 0;
				while (value)
				{
					++cat;
					value >>= 1;
				}
				const int symbol = (run << 4) | cat;
				s->bw->put(ac.code[symbol], ac.size[symbol]);
				const int amp = c < 0 ? c + (1 << cat) - 1 : c;
				s->bw->put((uint16_t)(amp & ((1 << cat) - 1)), cat);
				run = 0;
			}
			if (run > 0) s->bw->put(ac.code[0x00], ac.size[0x00]);
		}

		inline bool encode_jpeg(const RgbImage& img, std::vector<uint8_t>* out)
		{
			if (!out || img.width <= 0 || img.height <= 0) return false;
			out->clear();
			out->reserve(96 * 1024);

			float cos_table[64];
			for (int u = 0; u < 8; ++u)
				for (int x = 0; x < 8; ++x)
					cos_table[u * 8 + x] =
						cosf(((2.0f * x + 1.0f) * u * 3.14159265358979f) / 16.0f);

			EncoderState st{};
			BitWriter bw(out);
			st.lum_q = kLumQuant;
			st.chr_q = kChrQuant;
			build_huff(kDcLumBits, kDcValues, 12, &st.dc_lum);
			build_huff(kAcLumBits, kAcLumValues, 162, &st.ac_lum);
			build_huff(kDcChrBits, kDcValues, 12, &st.dc_chr);
			build_huff(kAcChrBits, kAcChrValues, 162, &st.ac_chr);
			st.bw = &bw;

			out->push_back(0xFF);
			out->push_back(0xD8);
			// APP0 JFIF 1.01, 1:1 aspect, no thumbnail.
			out->push_back(0xFF);
			out->push_back(0xE0);
			write16(out, 16);
			out->insert(out->end(), {'J', 'F', 'I', 'F', 0});
			out->push_back(1);
			out->push_back(1);
			out->push_back(0);
			write16(out, 1);
			write16(out, 1);
			out->push_back(0);
			out->push_back(0);

			write_dqt(out, 0, kLumQuant);
			write_dqt(out, 1, kChrQuant);
			write_dht(out, 0x00, kDcLumBits, kDcValues, 12);
			write_dht(out, 0x10, kAcLumBits, kAcLumValues, 162);
			write_dht(out, 0x01, kDcChrBits, kDcValues, 12);
			write_dht(out, 0x11, kAcChrBits, kAcChrValues, 162);

			// SOF0: 4:2:0, Y 2x2, chroma 1x1.
			out->push_back(0xFF);
			out->push_back(0xC0);
			write16(out, 17);
			out->push_back(8);
			write16(out, (uint16_t)img.height);
			write16(out, (uint16_t)img.width);
			out->push_back(3);
			out->push_back(1);
			out->push_back(0x22);
			out->push_back(0);
			out->push_back(2);
			out->push_back(0x11);
			out->push_back(1);
			out->push_back(3);
			out->push_back(0x11);
			out->push_back(1);

			out->push_back(0xFF);
			out->push_back(0xDA);
			write16(out, 12);
			out->push_back(3);
			out->push_back(1);
			out->push_back(0x00);
			out->push_back(2);
			out->push_back(0x11);
			out->push_back(3);
			out->push_back(0x11);
			out->push_back(0);
			out->push_back(63);
			out->push_back(0);

			const int mcu_w = (img.width + 15) / 16;
			const int mcu_h = (img.height + 15) / 16;
			float y_block[64];
			float cb_block[64];
			float cr_block[64];
			for (int my = 0; my < mcu_h; ++my)
			{
				for (int mx = 0; mx < mcu_w; ++mx)
				{
					int y_vals[256];
					int cb_vals[64];
					int cr_vals[64];
					for (int py = 0; py < 16; ++py)
					{
						for (int px = 0; px < 16; ++px)
						{
							const int sx = fit(mx * 16 + px, img.width - 1);
							const int sy = fit(my * 16 + py, img.height - 1);
							const uint8_t* p = &img.bgr[((size_t)sy * img.width + sx) * 3];
							const int b = p[0], g = p[1], r = p[2];
							y_vals[py * 16 + px] =
								((66 * r + 129 * g + 25 * b + 128) >> 8) + 16;
						}
					}
					for (int py = 0; py < 8; ++py)
					{
						for (int px = 0; px < 8; ++px)
						{
							int bsum = 0, gsum = 0, rsum = 0;
							for (int dy = 0; dy < 2; ++dy)
							{
								for (int dx = 0; dx < 2; ++dx)
								{
									const int sx = fit(mx * 16 + px * 2 + dx, img.width - 1);
									const int sy = fit(my * 16 + py * 2 + dy, img.height - 1);
									const uint8_t* p = &img.bgr[((size_t)sy * img.width + sx) * 3];
									bsum += p[0];
									gsum += p[1];
									rsum += p[2];
								}
							}
							const int b = bsum / 4, g = gsum / 4, r = rsum / 4;
							cb_vals[py * 8 + px] =
								((-38 * r - 74 * g + 112 * b + 128) >> 8) + 128;
							cr_vals[py * 8 + px] =
								((112 * r - 94 * g - 18 * b + 128) >> 8) + 128;
						}
					}

					for (int by = 0; by < 2; ++by)
					{
						for (int bx = 0; bx < 2; ++bx)
						{
							for (int py = 0; py < 8; ++py)
								for (int px = 0; px < 8; ++px)
									y_block[py * 8 + px] =
										(float)y_vals[(by * 8 + py) * 16 + bx * 8 + px] - 128.0f;
							encode_block(&st, y_block, st.lum_q, st.dc_lum, st.ac_lum,
							             &st.prev_dc_y, cos_table);
						}
					}
					for (int i = 0; i < 64; ++i)
					{
						cb_block[i] = (float)cb_vals[i] - 128.0f;
						cr_block[i] = (float)cr_vals[i] - 128.0f;
					}
					encode_block(&st, cb_block, st.chr_q, st.dc_chr, st.ac_chr,
					             &st.prev_dc_cb, cos_table);
					encode_block(&st, cr_block, st.chr_q, st.dc_chr, st.ac_chr,
					             &st.prev_dc_cr, cos_table);

					if (out->size() > kMaxJpegBytes)
					{
						out->clear();
						return false;
					}
				}
			}
			bw.finish();
			out->push_back(0xFF);
			out->push_back(0xD9);
			if (out->size() > kMaxJpegBytes)
			{
				out->clear();
				return false;
			}
			return true;
		}
	} // namespace impl

	// Captures the primary desktop at 960x540 and returns a baseline JPEG.
	inline bool capture_jpeg(std::vector<uint8_t>* out)
	{
		impl::RgbImage frame;
		if (!impl::grab_screen(&frame)) return false;
		return impl::encode_jpeg(frame, out);
	}
} // namespace host_capture
