#pragma once
#include "Json.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

/** Small helpers for the xWrite and xRead of every part. What is read may be damaged: nothing from it is used as an index before it has been held against what there is. */
namespace nefes::saved
{
constexpr int MostId = 1000000000;
inline int id(const Json& j) { return std::clamp(j.whole(), 0, MostId); }
inline Json list(const auto& numbers) { Json j = Json::array(); for (const auto& n : numbers) j.push(double(n)); return j; }
/** As many as there are; the rest keeps what it has. */
inline void read(const Json& j, auto& numbers, float least, float most) { for (size_t i = 0; i < numbers.size() && i < j.size(); ++i) numbers[i] = std::decay_t<decltype(numbers[0])>(std::clamp(j[i].num(), least, most)); }
inline std::vector<int> ids(const Json& j) { std::vector<int> all; for (const Json& q : j.list) all.push_back(q.whole(-1)); return all; }
/** In the order of their ids and each id once, as everybody expects them; `next` is beyond the last. */
inline void order(auto& all, int& next)
{
	std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.id < b.id; });
	all.erase(std::unique(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.id == b.id; }), all.end());
	if (!all.empty()) next = std::max(next, all.back().id + 1);
}
/** A whole field, exactly, so that a loaded town goes on like the one that was saved: one number when it is the same everywhere, otherwise its floats in base64. */
inline Json pack(const std::vector<float>& f)
{
	if (f.empty() || std::all_of(f.begin(), f.end(), [&](float v) { return v == f[0]; })) return f.empty() ? 0.f : f[0];
	static const char Digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::vector<uint8_t> b(f.size() * 4);
	std::memcpy(b.data(), f.data(), b.size());
	std::string s;
	s.reserve(b.size() * 4 / 3 + 4);
	for (size_t i = 0; i < b.size(); i += 3)
	{
		const uint32_t v = uint32_t(b[i]) << 16 | (i + 1 < b.size() ? uint32_t(b[i + 1]) << 8 : 0) | (i + 2 < b.size() ? uint32_t(b[i + 2]) : 0);
		for (int k = 3; k >= 0; --k) s += Digits[v >> (6 * k) & 63];
	}
	return s;
}
/** Back into a field that has its size already; what cannot be read stays as it is. */
inline void unpack(const Json& j, std::vector<float>& f, float least, float most)
{
	if (j.kind == Json::Number) { std::fill(f.begin(), f.end(), std::clamp(j.num(), least, most)); return; }
	const std::string& s = j.str();
	const size_t bytes = f.size() * 4;
	if (s.size() != (bytes + 2) / 3 * 4) return;
	std::vector<uint8_t> b(bytes + 3);
	auto digit = [](char c) -> uint32_t { return c >= 'A' && c <= 'Z' ? uint32_t(c - 'A') : c >= 'a' && c <= 'z' ? uint32_t(c - 'a' + 26) : c >= '0' && c <= '9' ? uint32_t(c - '0' + 52) : c == '+' ? 62u : 63u; };
	for (size_t i = 0, k = 0; i < s.size(); i += 4, k += 3)
	{
		const uint32_t v = digit(s[i]) << 18 | digit(s[i + 1]) << 12 | digit(s[i + 2]) << 6 | digit(s[i + 3]);
		b[k] = uint8_t(v >> 16); b[k + 1] = uint8_t(v >> 8); b[k + 2] = uint8_t(v);
	}
	std::memcpy(f.data(), b.data(), bytes);
	for (float& v : f) v = std::isfinite(v) ? std::clamp(v, least, most) : least;
}
}
