#pragma once

#define M_PI 3.14159265358979323846f
#define M_PI_F ((float)(M_PI))

#define DEG_TO_RAD_WV(x) ((float)(x) * (float)(M_PI_F / 180.f))
#define DEG_TO_RAD (static_cast<float>(M_PI) / 180.f)
#define FOV_DEG_TO_RAD (static_cast<float>(M_PI) / 360.f)

#define _powf(a, b) ((a) * (a))
#define _sinf(x) c_importer(sinf).safe()(x);
#define _cosf(x) c_importer(cosf).safe()(x)

namespace math
{
	namespace engine
	{
		template<typename T>
		inline T(abs)(T t)
		{
			return t > 0 ? t : -t;
		}

		__forceinline float fast_sqrt(float x)
		{
			union { int i; float x; } u;
			u.x = x; u.i = (u.i >> 1) + 0x1FC00000;
			u.x = u.x + x / u.x;
			return .25f * u.x + x / u.x;
		}

		auto cosf(float x) -> float
		{
			float cos_sign_tbl[] = { 1,-1,-1,1 };
			float cos_off_tbl[] = { 0.0, -M_PI / 2., 0, -M_PI / 2. };

			int quadrant;
			float x2, result;

			quadrant = (int)(x * (2. / M_PI));

			x = x - quadrant * (M_PI / 2.);

			quadrant = quadrant & 0x3;

			x += cos_off_tbl[quadrant];

			x2 = -(x * x);

			result = 0;

			result += 1. / (1. * 2 * 3 * 4 * 5 * 6 * 7 * 8);
			result *= x2;

			result += 1. / (1. * 2 * 3 * 4 * 5 * 6);
			result *= x2;

			result += 1. / (1. * 2 * 3 * 4);
			result *= x2;

			result += 1. / (1. * 2);
			result *= x2;

			result += 1;

			result *= cos_sign_tbl[quadrant];

			return result;
		}

		auto sinf(float x) -> float
		{
			float sin_off_tbl[] = { 0.0, -M_PI / 2., 0, -M_PI / 2. };
			float sin_sign_tbl[] = { 1,-1,-1,1 };

			int quadrant;
			float x2, result;

			quadrant = (int)(x * (2. / M_PI));

			x = x - quadrant * (M_PI / 2.);

			quadrant = (quadrant - 1) & 0x3;

			x += sin_off_tbl[quadrant];

			x2 = -(x * x);

			result = 0;

			result += 1. / (1. * 2 * 3 * 4 * 5 * 6 * 7 * 8);
			result *= x2;

			result += 1. / (1. * 2 * 3 * 4 * 5 * 6);
			result *= x2;

			result += 1. / (1. * 2 * 3 * 4);
			result *= x2;

			result += 1. / (1. * 2);
			result *= x2;

			result += 1;

			result *= sin_sign_tbl[quadrant];

			return result;
		}
	}

	namespace vector
	{
		class vector_2
		{
		public:
			float x, y;

			inline vector_2()
			{
				x = y = 0.0f;
			}

			inline vector_2(float X, float Y)
			{
				x = X; y = Y;
			}

			__forceinline float Dot(const vector_2& v2)
			{
				return x * v2.x + y * v2.y;
			}

			inline float& operator[](int i)
			{
				return ((float*)this)[i];
			}

			inline vector_2 operator+(float v) const
			{
				return vector_2(x + v, y + v);
			}

			inline vector_2 operator-(float v) const
			{
				return vector_2(x - v, y - v);
			}

			inline vector_2& operator+=(float v)
			{
				x += v; y += v; return *this;
			}

			inline vector_2& operator*=(float v)
			{
				x *= v; y *= v; return *this;
			}

			inline vector_2& operator*=(const vector_2& v)
			{
				x *= v.x; y *= v.y; return *this;
			}
			inline vector_2& operator/=(float v)
			{
				x /= v; y /= v; return *this;
			}

			inline vector_2 operator-(const vector_2& v) const
			{
				return vector_2(x - v.x, y - v.y);
			}

			inline vector_2 operator+(const vector_2& v) const
			{
				return vector_2(x + v.x, y + v.y);
			}

			inline vector_2& operator+=(const vector_2& v)
			{
				x += v.x; y += v.y; return *this;
			}

			inline vector_2& operator-=(const vector_2& v)
			{
				x -= v.x; y -= v.y; return *this;
			}

			inline vector_2 operator/(float v) const
			{
				return vector_2(x / v, y / v);
			}

			inline vector_2 operator*(float v) const
			{
				return vector_2(x * v, y * v);
			}

			inline vector_2 operator/(const vector_2& v) const
			{
				return vector_2(x / v.x, y / v.y);
			}

			inline bool zero() const
			{
				return (x > -0.1f && x < 0.1f && y > -0.1f && y < 0.1f);
			}

			inline float length()
			{
				return math::engine::fast_sqrt((x * x) + (y * y));
			}

			inline void normalize()
			{
				while (x > 89.0f) x -= 180.f;
				while (x < -89.0f) x += 180.f;
				while (y > 180.f) y -= 360.f;
				while (y < -180.f) y += 360.f;
			}

			inline void clamp()
			{
				if (x > 180.0f) y = 180.0f; else if (y < -180.0f) y = -180.0f;
				if (x > 89.0f) x = 89.0f; else if (x < -89.0f) x = -89.0f;
			}
		};

		class vector_3
		{
		public:
			double x, y, z;

			inline  vector_3()
			{
				x = y = z = 0.0f;
			}

			inline  vector_3(double X, double Y, double Z)
			{
				x = X; y = Y; z = Z;
			}

			inline double& operator[](int i)
			{
				return ((double*)this)[i];
			}

			inline double operator[](int i) const
			{
				return ((double*)this)[i];
			}

			inline vector_3& operator+=(double v)
			{
				x += v; y += v; z += v; return *this;
			}

			inline vector_3& operator-=(double v)
			{
				x -= v; y -= v; z -= v; return *this;
			}

			inline vector_3& operator-=(const vector_3& v)
			{
				x -= v.x; y -= v.y; z -= v.z; return *this;
			}

			inline vector_3 operator*(double v) const
			{
				return vector_3(x * v, y * v, z * v);
			}

			inline vector_3 operator/(double v) const
			{
				return vector_3(x / v, y / v, z / v);
			}

			inline vector_3& operator+=(const vector_3& v)
			{
				x += v.x; y += v.y; z += v.z; return *this;
			}

			inline vector_3 operator-(const vector_3& v) const
			{
				return vector_3(x - v.x, y - v.y, z - v.z);
			}

			inline vector_3 operator+(const vector_3& v) const
			{
				return vector_3(x + v.x, y + v.y, z + v.z);
			}

			inline vector_3& operator/=(double v)
			{
				x /= v; y /= v; z /= v; return *this;
			}

			inline bool zero() const
			{
				return (x > -0.1f && x < 0.1f && y > -0.1f && y < 0.1f && z > -0.1f && z < 0.1f);
			}

			double dot(vector_3 input) const
			{
				return (x * input.x) + (y * input.y) + (z * input.z);
			}

			inline double length() const
			{
				return math::engine::fast_sqrt((x * x) + (y * y) + (z * z));
			}

			inline double magnitude(vector_3 a)
			{
				vector_3 result = (a - vector_3(x, y, z));

				return result.length();
			}

			inline double distance(vector_3 ape) const
			{
				return (*this - ape).length();
			}

			inline void clamp()
			{
				if (x > 180.0f) y = 180.0f; else if (y < -180.0f) y = -180.0f;
				if (x > 89.0f) x = 89.0f; else if (x < -89.0f) x = -89.0f;
				z = 0;
			}
		};

		struct quat
		{
			double x;
			double y;
			double z;
			double w;
		};
	}

	namespace matrix
	{
		struct float3x4
		{
			float _11, _12, _13, _14;
			float _21, _22, _23, _24;
			float _31, _32, _33, _34;
		};

		struct matrix_a
		{
			float        _11, _12, _13, _14;
			float        _21, _22, _23, _24;
			float        _31, _32, _33, _34;
			float        _41, _42, _43, _44;
		};

		struct matrix_b
		{
			float m[4][4];

			static matrix_b create(math::vector::vector_3 rotation, math::vector::vector_3 origin = { 0.f, 0.f, 0.f })
			{
				const float rad_pitch = rotation.x * DEG_TO_RAD;
				const float rad_yaw = rotation.y * DEG_TO_RAD;
				const float rad_roll = rotation.z * DEG_TO_RAD;

				const float sin_pitch = math::engine::sinf(rad_pitch);
				const float cos_pitch = math::engine::cosf(rad_pitch);
				const float sin_yaw = math::engine::sinf(rad_yaw);
				const float cos_yaw = math::engine::cosf(rad_yaw);
				const float sin_roll = math::engine::sinf(rad_roll);
				const float cos_roll = math::engine::cosf(rad_roll);

				matrix_b matrix{};
				matrix.m[0][0] = cos_pitch * cos_yaw;
				matrix.m[0][1] = cos_pitch * sin_yaw;
				matrix.m[0][2] = sin_pitch;
				matrix.m[0][3] = 0.f;

				matrix.m[1][0] = sin_roll * sin_pitch * cos_yaw - cos_roll * sin_yaw;
				matrix.m[1][1] = sin_roll * sin_pitch * sin_yaw + cos_roll * cos_yaw;
				matrix.m[1][2] = -sin_roll * cos_pitch;
				matrix.m[1][3] = 0.f;

				matrix.m[2][0] = -cos_roll * sin_pitch * cos_yaw - sin_roll * sin_yaw;
				matrix.m[2][1] = cos_yaw * sin_roll - cos_roll * sin_pitch * sin_yaw;
				matrix.m[2][2] = cos_roll * cos_pitch;
				matrix.m[2][3] = 0.f;

				matrix.m[3][0] = origin.x;
				matrix.m[3][1] = origin.y;
				matrix.m[3][2] = origin.z;
				matrix.m[3][3] = 1.f;

				return matrix;
			}
		};

		matrix_a matrix_multiplication(matrix_a pM1, matrix_a pM2)
		{
			matrix_a pOut;
			pOut._11 = pM1._11 * pM2._11 + pM1._12 * pM2._21 + pM1._13 * pM2._31 + pM1._14 * pM2._41;
			pOut._12 = pM1._11 * pM2._12 + pM1._12 * pM2._22 + pM1._13 * pM2._32 + pM1._14 * pM2._42;
			pOut._13 = pM1._11 * pM2._13 + pM1._12 * pM2._23 + pM1._13 * pM2._33 + pM1._14 * pM2._43;
			pOut._14 = pM1._11 * pM2._14 + pM1._12 * pM2._24 + pM1._13 * pM2._34 + pM1._14 * pM2._44;
			pOut._21 = pM1._21 * pM2._11 + pM1._22 * pM2._21 + pM1._23 * pM2._31 + pM1._24 * pM2._41;
			pOut._22 = pM1._21 * pM2._12 + pM1._22 * pM2._22 + pM1._23 * pM2._32 + pM1._24 * pM2._42;
			pOut._23 = pM1._21 * pM2._13 + pM1._22 * pM2._23 + pM1._23 * pM2._33 + pM1._24 * pM2._43;
			pOut._24 = pM1._21 * pM2._14 + pM1._22 * pM2._24 + pM1._23 * pM2._34 + pM1._24 * pM2._44;
			pOut._31 = pM1._31 * pM2._11 + pM1._32 * pM2._21 + pM1._33 * pM2._31 + pM1._34 * pM2._41;
			pOut._32 = pM1._31 * pM2._12 + pM1._32 * pM2._22 + pM1._33 * pM2._32 + pM1._34 * pM2._42;
			pOut._33 = pM1._31 * pM2._13 + pM1._32 * pM2._23 + pM1._33 * pM2._33 + pM1._34 * pM2._43;
			pOut._34 = pM1._31 * pM2._14 + pM1._32 * pM2._24 + pM1._33 * pM2._34 + pM1._34 * pM2._44;
			pOut._41 = pM1._41 * pM2._11 + pM1._42 * pM2._21 + pM1._43 * pM2._31 + pM1._44 * pM2._41;
			pOut._42 = pM1._41 * pM2._12 + pM1._42 * pM2._22 + pM1._43 * pM2._32 + pM1._44 * pM2._42;
			pOut._43 = pM1._41 * pM2._13 + pM1._42 * pM2._23 + pM1._43 * pM2._33 + pM1._44 * pM2._43;
			pOut._44 = pM1._41 * pM2._14 + pM1._42 * pM2._24 + pM1._43 * pM2._34 + pM1._44 * pM2._44;

			return pOut;
		}

		struct f_transform
		{
			math::vector::quat rot;
			math::vector::vector_3 translation;
			char pad[4];
			math::vector::vector_3 scale;
			char pad1[4];

			matrix_a to_matrix_with_scale() const
			{
				matrix_a m;
				m._41 = translation.x;
				m._42 = translation.y;
				m._43 = translation.z;

				float x2 = rot.x + rot.x;
				float y2 = rot.y + rot.y;
				float z2 = rot.z + rot.z;

				float xx2 = rot.x * x2;
				float yy2 = rot.y * y2;
				float zz2 = rot.z * z2;
				m._11 = (1.0f - (yy2 + zz2)) * scale.x;
				m._22 = (1.0f - (xx2 + zz2)) * scale.y;
				m._33 = (1.0f - (xx2 + yy2)) * scale.z;

				float yz2 = rot.y * z2;
				float wx2 = rot.w * x2;
				m._32 = (yz2 - wx2) * scale.z;
				m._23 = (yz2 + wx2) * scale.y;

				float xy2 = rot.x * y2;
				float wz2 = rot.w * z2;
				m._21 = (xy2 - wz2) * scale.y;
				m._12 = (xy2 + wz2) * scale.x;

				float xz2 = rot.x * z2;
				float wy2 = rot.w * y2;
				m._31 = (xz2 + wy2) * scale.z;
				m._13 = (xz2 - wy2) * scale.x;

				m._14 = 0.0f;
				m._24 = 0.0f;
				m._34 = 0.0f;
				m._44 = 1.0f;

				return m;
			}
		};
	}
}
