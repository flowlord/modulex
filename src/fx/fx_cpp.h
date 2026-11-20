// fx_cpp.h — couche de compatibilité HLSL pour C++.
//
// Les effets de LIGT sont écrits une seule fois, dans un sous-ensemble commun
// au HLSL (Direct3D 11, shaders de calcul) et au C++20 : types float2/3/4,
// fonctions intrinsèques (lerp, saturate, smoothstep, frac…), accès aux
// composantes par .x .y .z .w uniquement (pas de swizzle). Ce fichier fournit
// ces types et fonctions côté C++ pour le rendu CPU de référence et les tests.
//
// Règles du dialecte (voir docs/ARCHITECTURE.md) :
//  - pas de swizzle : utiliser rgb(v), xy(v), float3(v2, z)… ;
//  - pas de conversion implicite scalaire → vecteur : écrire f3(s) ;
//  - fonctions précédées de FXFN, constantes de FX_CONST ;
//  - aucun paramètre out/inout : retourner une structure.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ligt::fx {

using uint = std::uint32_t;

struct float2 {
    float x = 0.0f, y = 0.0f;
    constexpr float2() = default;
    constexpr float2(float a, float b) : x(a), y(b) {}
};

struct float3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    constexpr float3() = default;
    constexpr float3(float a, float b, float c) : x(a), y(b), z(c) {}
    constexpr float3(float2 v, float c) : x(v.x), y(v.y), z(c) {}
};

struct float4 {
    float x = 0.0f, y = 0.0f, z = 0.0f, w = 0.0f;
    constexpr float4() = default;
    constexpr float4(float a, float b, float c, float d) : x(a), y(b), z(c), w(d) {}
    constexpr float4(float3 v, float d) : x(v.x), y(v.y), z(v.z), w(d) {}
    constexpr float4(float2 a, float2 b) : x(a.x), y(a.y), z(b.x), w(b.y) {}
};

// ---- opérateurs composante par composante ----------------------------------
#define LIGT_FX_VEC_OPS(T, APPLY)                                                       \
    inline constexpr T operator+(T a, T b) { return APPLY(a, b, +); }                  \
    inline constexpr T operator-(T a, T b) { return APPLY(a, b, -); }                  \
    inline constexpr T operator*(T a, T b) { return APPLY(a, b, *); }                  \
    inline constexpr T operator/(T a, T b) { return APPLY(a, b, /); }                  \
    inline constexpr T &operator+=(T &a, T b) { a = a + b; return a; }                 \
    inline constexpr T &operator-=(T &a, T b) { a = a - b; return a; }                 \
    inline constexpr T &operator*=(T &a, T b) { a = a * b; return a; }                 \
    inline constexpr T &operator/=(T &a, T b) { a = a / b; return a; }

#define LIGT_FX_APPLY2(a, b, op) float2((a).x op (b).x, (a).y op (b).y)
#define LIGT_FX_APPLY3(a, b, op) float3((a).x op (b).x, (a).y op (b).y, (a).z op (b).z)
#define LIGT_FX_APPLY4(a, b, op) float4((a).x op (b).x, (a).y op (b).y, (a).z op (b).z, (a).w op (b).w)
LIGT_FX_VEC_OPS(float2, LIGT_FX_APPLY2)
LIGT_FX_VEC_OPS(float3, LIGT_FX_APPLY3)
LIGT_FX_VEC_OPS(float4, LIGT_FX_APPLY4)
#undef LIGT_FX_APPLY2
#undef LIGT_FX_APPLY3
#undef LIGT_FX_APPLY4
#undef LIGT_FX_VEC_OPS

inline constexpr float2 operator*(float2 a, float s) { return float2(a.x * s, a.y * s); }
inline constexpr float2 operator*(float s, float2 a) { return float2(a.x * s, a.y * s); }
inline constexpr float2 operator/(float2 a, float s) { return float2(a.x / s, a.y / s); }
inline constexpr float2 operator-(float2 a) { return float2(-a.x, -a.y); }
inline constexpr float3 operator*(float3 a, float s) { return float3(a.x * s, a.y * s, a.z * s); }
inline constexpr float3 operator*(float s, float3 a) { return float3(a.x * s, a.y * s, a.z * s); }
inline constexpr float3 operator/(float3 a, float s) { return float3(a.x / s, a.y / s, a.z / s); }
inline constexpr float3 operator-(float3 a) { return float3(-a.x, -a.y, -a.z); }
inline constexpr float4 operator*(float4 a, float s) { return float4(a.x * s, a.y * s, a.z * s, a.w * s); }
inline constexpr float4 operator*(float s, float4 a) { return float4(a.x * s, a.y * s, a.z * s, a.w * s); }
inline constexpr float4 operator/(float4 a, float s) { return float4(a.x / s, a.y / s, a.z / s, a.w / s); }
inline constexpr float4 operator-(float4 a) { return float4(-a.x, -a.y, -a.z, -a.w); }

// ---- fonctions intrinsèques HLSL --------------------------------------------
inline float abs(float x) { return std::fabs(x); }
inline float min(float a, float b) { return a < b ? a : b; }
inline float max(float a, float b) { return a > b ? a : b; }
inline int min(int a, int b) { return a < b ? a : b; }
inline int max(int a, int b) { return a > b ? a : b; }
inline float clamp(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline int clamp(int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float saturate(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float floor(float x) { return std::floor(x); }
inline float ceil(float x) { return std::ceil(x); }
inline float round(float x) { return std::nearbyint(x); }
inline float frac(float x) { return x - std::floor(x); }
inline float fmod(float x, float y) { return std::fmod(x, y); }
inline float sqrt(float x) { return std::sqrt(x); }
inline float rsqrt(float x) { return 1.0f / std::sqrt(x); }
inline float pow(float x, float y) { return std::pow(x, y); }
inline float exp(float x) { return std::exp(x); }
inline float exp2(float x) { return std::exp2(x); }
inline float log(float x) { return std::log(x); }
inline float log2(float x) { return std::log2(x); }
inline float sin(float x) { return std::sin(x); }
inline float cos(float x) { return std::cos(x); }
inline float tan(float x) { return std::tan(x); }
inline float asin(float x) { return std::asin(x); }
inline float acos(float x) { return std::acos(x); }
inline float atan(float x) { return std::atan(x); }
inline float atan2(float y, float x) { return std::atan2(y, x); }
inline float sign(float x) { return x > 0.0f ? 1.0f : (x < 0.0f ? -1.0f : 0.0f); }
inline float step(float edge, float x) { return x >= edge ? 1.0f : 0.0f; }
inline float smoothstep(float e0, float e1, float x)
{
    const float t = saturate((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}

inline float2 abs(float2 v) { return float2(abs(v.x), abs(v.y)); }
inline float3 abs(float3 v) { return float3(abs(v.x), abs(v.y), abs(v.z)); }
inline float2 min(float2 a, float2 b) { return float2(min(a.x, b.x), min(a.y, b.y)); }
inline float2 max(float2 a, float2 b) { return float2(max(a.x, b.x), max(a.y, b.y)); }
inline float3 min(float3 a, float3 b) { return float3(min(a.x, b.x), min(a.y, b.y), min(a.z, b.z)); }
inline float3 max(float3 a, float3 b) { return float3(max(a.x, b.x), max(a.y, b.y), max(a.z, b.z)); }
inline float3 saturate(float3 v) { return float3(saturate(v.x), saturate(v.y), saturate(v.z)); }
inline float4 saturate(float4 v) { return float4(saturate(v.x), saturate(v.y), saturate(v.z), saturate(v.w)); }
inline float2 lerp(float2 a, float2 b, float t) { return a + (b - a) * t; }
inline float3 lerp(float3 a, float3 b, float t) { return a + (b - a) * t; }
inline float4 lerp(float4 a, float4 b, float t) { return a + (b - a) * t; }
inline float3 floor(float3 v) { return float3(floor(v.x), floor(v.y), floor(v.z)); }
inline float3 pow(float3 v, float3 e) { return float3(pow(v.x, e.x), pow(v.y, e.y), pow(v.z, e.z)); }
inline float dot(float2 a, float2 b) { return a.x * b.x + a.y * b.y; }
inline float dot(float3 a, float3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float dot(float4 a, float4 b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
inline float length(float2 v) { return std::sqrt(dot(v, v)); }
inline float length(float3 v) { return std::sqrt(dot(v, v)); }
inline float distance(float2 a, float2 b) { return length(a - b); }
inline float2 normalize(float2 v) { return v * rsqrt(dot(v, v)); }
inline float3 normalize(float3 v) { return v * rsqrt(dot(v, v)); }
inline float3 cross(float3 a, float3 b)
{
    return float3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
inline float3 reflect(float3 i, float3 n) { return i - n * (2.0f * dot(i, n)); }

} // namespace ligt::fx

// Mots-clés du dialecte côté C++.
#define FXFN inline
#define FX_CONST static constexpr
#define FX_UNROLL
#define FX_LOOP
#define FX_BRANCH
