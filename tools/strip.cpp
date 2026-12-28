// strip.sh: draws movements of data/moves.json on people of build/bind as rows of pictures, with the very code of the game (Life/NefesMoves.cpp).
#include "../engine/Source/Nefes/Life/NefesMoves.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
using namespace nefes;
struct Body { int nv = 0, nf = 0; std::vector<Vec> q; std::vector<int> k, f; std::vector<float> w, uv; std::vector<unsigned char> px; };
static std::string text(const std::string& path) { std::ifstream f(path, std::ios::binary); return { std::istreambuf_iterator<char>(f), {} }; }
static bool load(Body& b, const std::string& path)
{
	const std::string s = text(path); if (s.size() < 8) return false;
	const char* p = s.data(); auto Take = [&](void* to, size_t n) { std::memcpy(to, p, n); p += n; };
	Take(&b.nv, 4); Take(&b.nf, 4); const size_t v = size_t(b.nv), f = size_t(b.nf); b.q.resize(v); b.k.resize(v * 4); b.w.resize(v * 4); b.f.resize(f * 3); b.uv.resize(f * 6); b.px.resize(256 * 256 * 3);
	Take(b.q.data(), v * 12); Take(b.k.data(), v * 16); Take(b.w.data(), v * 16); Take(b.f.data(), f * 12); Take(b.uv.data(), f * 24); Take(b.px.data(), b.px.size()); return true;
}
int main(int argc, char** argv)
{
	// strip <root> <out.ppm> <cell> <frames> <angle> <folk -2: by name> <old> <names,> <moves,> <from how high, in degrees>
	if (argc < 10) return 2;
	const std::string root = argv[1]; const int cell = std::atoi(argv[3]), frames = std::atoi(argv[4]), folk = std::atoi(argv[6]); const float angle = float(std::atof(argv[5])) * .01745329f; const bool old = std::atoi(argv[7]);
	const float high = argc > 10 ? float(std::atof(argv[10])) * .01745329f : .2217f, Sin = std::sin(high), Cos = std::cos(high);
	auto Split = [](std::string s) { std::vector<std::string> r; size_t i; while ((i = s.find(',')) != std::string::npos) { r.push_back(s.substr(0, i)); s.erase(0, i + 1); } r.push_back(s); return r; };
	std::string wrong; const Json file = Json::parse(text(root + "/data/moves.json"), wrong), told = Json::parse(text(root + "/data/beden.json"), wrong); Moves moves; if (wrong.empty()) wrong = moves.read(file);
	if (!wrong.empty()) { std::fprintf(stderr, "moves.json: %s\n", wrong.c_str()); return 1; }
	// Nobody ever holds one straight arm out, ahead or aside and up, while the other is down: with a flat hand that is the Hitler salute, whatever it was meant to be. Answers the elbow in degrees (180: straight), or 0.
	// And whoever holds one hand up while the other is down lets the upper arm hang, 35 degrees below level or more: from behind and above a level one looks like an arm stretched out, however much the elbow is bent. `level`: not asked of the forms of a calling, whose knees and other arm say what they are. An elbow drawn far back, as in running, is not held out. Answers 360 + degrees below level.
	// Also on the way from one movement into the other, as the shader mixes them: so much `t` of M, the rest of W.
	auto salutes = [](const Rig& rig, const Mat* M, const Mat* W, float t, int s, bool level)
	{
		auto at = [&](int bone, Vec q) { const Vec a = M[bone].at(q), b = W[bone].at(q); return Vec{ b.x + (a.x - b.x) * t, b.y + (a.y - b.y) * t, b.z + (a.z - b.z) * t }; };
		// in lengths of the whole arm: half way between two movements an arm is drawn shorter, and one that is folded is not held out
		auto far = [&](int a, int b) { const Vec p = rig.at[size_t(a)], q = rig.at[size_t(b)]; return std::sqrt((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y) + (p.z - q.z) * (p.z - q.z)); };
		const Vec c = rig.at[Chest], c0 = at(Chest, c), c1 = at(Chest, { c.x + 1, c.y, c.z }); const float ax = c1.x - c0.x, ay = c1.y - c0.y, al = std::max(.001f, std::hypot(ax, ay)); float bent[2], ahead[2], up[2], out[2], hangs[2], back[2];
		for (int k = 0; k < 2; ++k)
		{
			const int b = k ? ArmR : ArmL; const Vec p = at(b, rig.at[size_t(b)]), e = at(b + 1, rig.at[size_t(b) + 1]), w = at(b + 2, rig.at[size_t(b) + 2]), u{ e.x - p.x, e.y - p.y, e.z - p.z }, v{ w.x - e.x, w.y - e.y, w.z - e.z };
			const float lu = std::max(.01f, std::sqrt(u.x * u.x + u.y * u.y + u.z * u.z)), lv = std::max(.01f, std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z)), arm = std::max(.01f, far(b, b + 1) + far(b + 1, b + 2));
			bent[k] = 180 - std::acos(std::clamp((u.x * v.x + u.y * v.y + u.z * v.z) / (lu * lv), -1.f, 1.f)) * 57.29578f; ahead[k] = ((w.x - p.x) * ax + (w.y - p.y) * ay) / al / arm; up[k] = (w.z - p.z) / arm; out[k] = std::hypot(w.x - p.x, w.y - p.y) / arm; hangs[k] = -std::asin(std::clamp(u.z / lu, -1.f, 1.f)) * 57.29578f; back[k] = -(u.x * ax + u.y * ay) / al / lu;
		}
		if (level && up[s] > -.15f && up[1 - s] < -.4f && hangs[s] < 35 && back[s] < .4f) return 360 + hangs[s];
		return bent[s] > 112 && ahead[s] > -.3f && up[s] > -.2f && out[s] > .3f && std::hypot(out[s], up[s]) > .6f && up[1 - s] < std::min(-.1f, up[s] - .2f) ? bent[s] : 0.f;
	};
	if (std::string(argv[9]) == "check")
	{	// for every bound body: a foot on the ground does not slide while the body goes on, nobody floats or sinks, and no bone flies away
		auto held = [](const Move& m) { return !m.tool.empty() && m.tool != "bag" && m.tool != "bowl"; };      // a hammer in the hand says what it is
		auto amid = [](const Move& m) { for (const char* e : { "_a", "_b", "_big", "_many" }) if (const size_t n = std::strlen(e); m.id.size() > n && m.id.compare(m.id.size() - n, n, e) == 0) return true; return false; };      // between the first and the last form of a calling: never from standing or from work
		auto form = [](const Move& m) { for (const char* e : { "fire_", "water_", "stone_", "wind_" }) if (m.id.rfind(e, 0) == 0) return true; return false; };
		auto says = [](float stiff) { char s[80]; stiff >= 270 ? std::snprintf(s, sizeof s, "upper arm only %.0f degrees below level", double(stiff - 360)) : std::snprintf(s, sizeof s, "elbow %.0f degrees", double(stiff)); return std::string(s); };
		int bad = 0; for (const auto& [name, j] : told.fields) for (int f = -1; f < 4; ++f)
		{
			Rig rig; if (!rig.read(j)) { std::printf("WRONG %s: no joints\n", name.c_str()); ++bad; continue; } const std::vector<Mat> all = moves.bake(rig, f, f == 3);
			for (const Move& m : moves.list)
			{
				float slides = 0, low = 9, high = -9, far = 0, stiff = 0; int when = 0; const char* foot[] = { "left", "right" }; int at = 0;
				for (int r = 0; r < m.rows; ++r)
				{
					const Mat* M = &all[size_t(m.first + r) * Bones]; float under = 9;
					for (int b = 0; b < Bones; ++b) { const Vec q = M[b].at(rig.at[size_t(b)]); far = std::max({ far, std::fabs(q.x), std::fabs(q.y), std::fabs(q.z) }); if (!std::isfinite(q.x + q.y + q.z)) far = 99; }
					for (int s = 0; s < 2; ++s)
					{
						const int b = s ? FootR : FootL; const float leg = rig.leg(); const Vec toe{ rig.at[size_t(b)].x + .155f * leg, rig.at[size_t(b)].y, 0 }, heel{ rig.at[size_t(b)].x - .06f * leg, rig.at[size_t(b)].y, 0 };
						for (const Vec& p : { toe, heel })
						{
							const Vec now = M[b].at(p); under = std::min(under, now.z); if (!r || m.stride <= 0) continue;
							const Vec was = all[size_t(m.first + r - 1) * Bones + size_t(b)].at(p); const float slide = std::fabs(now.x - was.x + m.stride * leg / float(m.rows - 1));
							if (now.z < .002f && was.z < .002f && slide > slides) slides = slide, at = r * 2 + s;
						}
					}
					low = std::min(low, under); high = std::max(high, under);
					for (int s = 0; s < 2 && !held(m); ++s) for (float t : { 1.f, .8f, .6f, .4f, .2f }) if (const float b = amid(m) && t < 1 ? 0 : salutes(rig, M, &all[size_t(moves.list[size_t(moves.find("stand"))].first) * Bones], t, s, !form(m) && m.id != "sleep"); b > stiff) stiff = b, when = r * 2 + s;
				}
				const bool stands = (*m.tracks)["seat"].num() == 0 && !m.tracks->has("root") && m.id != "run" && m.id != "dance";
				if (stiff > 0) { std::printf("WRONG %s, people %d, %s: one straight arm held out (%s, row %d of %d, %s), as in the Hitler salute\n", name.c_str(), f, m.id.c_str(), when & 1 ? "right" : "left", when / 2, m.rows, says(stiff).c_str()); ++bad; }
				if (far > 2.6f || low < -.03f || (stands && high > .03f) || slides > .021f) { std::printf("WRONG %s, people %d, %s: slides %.0f mm a row (row %d, %s), lowest foot %.0f to %.0f mm, reaches %.1f m\n", name.c_str(), f, m.id.c_str(), double(slides * 1000), at / 2, foot[at & 1], double(low * 1000), double(high * 1000), double(far)); ++bad; }
			}
			// every movement half way into every other, at four moments of each; what is done once is left at its end and begun at its beginning
			for (size_t a = 0; a < moves.list.size(); ++a) for (size_t b = 0; b < moves.list.size(); ++b)
			{
				const Move &A = moves.list[a], &B = moves.list[b]; if (a == b || held(A) || held(B) || ((amid(A) || amid(B)) && A.id.substr(0, A.id.find('_')) != B.id.substr(0, B.id.find('_')))) continue;
				float stiff = 0; for (int k = 0; k < 32; ++k) stiff = std::max(stiff, salutes(rig, &all[size_t(A.first + (A.once ? 4 : k & 3) * (A.rows - 1) / 4) * Bones], &all[size_t(B.first + (B.once ? 0 : k >> 2 & 3) * (B.rows - 1) / 4) * Bones], .5f, k >> 4, (A.id.rfind("wave", 0) == 0 || B.id.rfind("wave", 0) == 0) && A.id != "sleep" && B.id != "sleep"));
				if (stiff > 0) { std::printf("WRONG %s, people %d, %s>%s: one straight arm held out half way (%s), as in the Hitler salute\n", name.c_str(), f, A.id.c_str(), B.id.c_str(), says(stiff).c_str()); ++bad; }
			}
		}
		std::printf("%zu bodies, %zu movements, %d rows: %d wrong\n", told.size(), moves.list.size(), moves.rows(), bad); return bad > 0;
	}
	std::vector<std::string> names = Split(argv[8]), ids = Split(argv[9]); if (ids[0] == "all") { ids.clear(); for (const Move& m : moves.list) ids.push_back(m.id); }
	const int W = cell * frames, H = cell * int(names.size() * ids.size()); std::vector<unsigned char> img(size_t(W * H * 3), 222); std::vector<float> depth(size_t(W * H), -1e9f);
	int row = 0; for (const std::string& name : names)
	{
		Body b; Rig rig; if (!load(b, root + "/build/bind/" + name + ".bin") || !rig.read(told[name])) { std::fprintf(stderr, "%s: not bound (tools/bind.py show=1)\n", name.c_str()); return 1; }
		int f = folk; if (f == -2) { f = -1; const char* F[] = { "kor", "akar", "kaya", "esin" }; for (int i = 0; i < 4; ++i) if (name.find(F[i]) != std::string::npos) f = i; }
		const std::vector<Mat> all = moves.bake(rig, f, old); const float scale = float(cell) / 2.3f;
		for (const std::string& id : ids)
		{
			const bool rest = id == "rest"; const size_t way = id.find('>'); const int m = rest ? 0 : moves.find(id.substr(0, way)), to = way == std::string::npos ? m : moves.find(id.substr(way + 1)); if (m < 0 || to < 0) { std::fprintf(stderr, "no move %s\n", id.c_str()); return 1; } const Move& mv = moves.list[size_t(m)];
			for (int c = 0; c < frames; ++c)
			{
				const int r = mv.first + int(std::lround(float(c) / float(mv.once ? std::max(1, frames - 1) : frames) * float(mv.rows - 1))); static const std::vector<Mat> Still(Bones); const Mat* M = rest ? Still.data() : &all[size_t(r) * Bones];
				std::vector<Mat> mix(Bones); if (to != m)
				{	// from one movement into the other, as the shader mixes them
					const float t = float(c) / float(std::max(1, frames - 1)); const Mat *a = &all[size_t(mv.first) * Bones], *z = &all[size_t(moves.list[size_t(to)].first) * Bones];
					for (size_t i = 0; i < size_t(Bones); ++i) for (size_t k = 0; k < 12; ++k) mix[i].m[k] = a[i].m[k] + (z[i].m[k] - a[i].m[k]) * t;
					M = mix.data();
				}
				std::vector<Vec> s(b.q.size()); const float turn = angle + (rest ? float(c) * 6.2832f / float(frames) : 0.f), ca = std::cos(turn), sa = std::sin(turn);
				for (size_t v = 0; v < s.size(); ++v)
				{
					Vec o; for (size_t i = 0; i < 4; ++i) if (const float w = b.w[v * 4 + i]; w > 0) { const Vec g = M[b.k[v * 4 + i]].at(b.q[v]); o.x += g.x * w; o.y += g.y * w; o.z += g.z * w; }
					// angle 0: seen from the left side, going to the left of the picture; 90: from the front
					const float right = -o.x * ca + o.y * sa, near_ = o.x * sa + o.y * ca, down = o.z * Cos - near_ * Sin; s[v] = { (float(c) + .5f) * float(cell) + right * scale, float(row + 1) * float(cell) - .16f * float(cell) - down * scale, near_ };
				}
				auto Dot = [&](int x, int y, float z, const unsigned char* p, float light) { if (x < c * cell || x >= (c + 1) * cell || y < row * cell || y >= (row + 1) * cell) return; float& d = depth[size_t(y * W + x)]; if (z < d) return; d = z; for (int i = 0; i < 3; ++i) img[size_t((y * W + x) * 3 + i)] = (unsigned char)(float(p[i]) * light); };
				// the ground: a line every half metre
				static const unsigned char Line[3] = { 170, 165, 155 }; for (int g = -2; g <= 2; ++g) for (int i = -100; i <= 100; ++i) { const float X = float(g) * .5f, Y = float(i) * .01f; for (int k = 0; k < 2; ++k) { const float x = k ? X : Y, y = k ? Y : X, right = -x * ca + y * sa, n = x * sa + y * ca; Dot(int((float(c) + .5f) * float(cell) + right * scale), int(float(row + 1) * float(cell) - .16f * float(cell) + n * Sin * scale), -50, Line, 1); } }
				for (size_t t = 0; t < size_t(b.nf); ++t)
				{
					const Vec A = s[size_t(b.f[t * 3])], B = s[size_t(b.f[t * 3 + 1])], C = s[size_t(b.f[t * 3 + 2])]; const float area = (B.x - A.x) * (C.y - A.y) - (B.y - A.y) * (C.x - A.x); if (std::fabs(area) < 1e-6f) continue;
					const Vec e1{ B.x - A.x, B.y - A.y, (B.z - A.z) * scale }, e2{ C.x - A.x, C.y - A.y, (C.z - A.z) * scale }; const Vec n{ e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x }; const float l = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z) + 1e-9f, side = n.z < 0 ? -1.f : 1.f, light = std::clamp(.72f + .3f * (-n.y * .7f + n.x * .5f) / l * side, .35f, 1.f);
					for (int y = int(std::max(0.f, std::min({ A.y, B.y, C.y }))); y <= int(std::max({ A.y, B.y, C.y })); ++y) for (int x = int(std::max(0.f, std::min({ A.x, B.x, C.x }))); x <= int(std::max({ A.x, B.x, C.x })); ++x)
					{
						const float X = float(x) + .5f, Y = float(y) + .5f, u = ((X - A.x) * (C.y - A.y) - (Y - A.y) * (C.x - A.x)) / area, v = ((B.x - A.x) * (Y - A.y) - (B.y - A.y) * (X - A.x)) / area; if (u < 0 || v < 0 || u + v > 1) continue;
						const float* T = &b.uv[t * 6]; const float U = T[0] + u * (T[2] - T[0]) + v * (T[4] - T[0]), V = T[1] + u * (T[3] - T[1]) + v * (T[5] - T[1]); const int px = std::clamp(int((U - std::floor(U)) * 256), 0, 255), py = std::clamp(int((V - std::floor(V)) * 256), 0, 255);
						unsigned char own[3]; if (rest) { const size_t v0 = size_t(b.f[t * 3]); float mix[3] = {}; for (size_t i = 0; i < 4; ++i) { const int k = b.k[v0 * 4 + i]; const float w = b.w[v0 * 4 + i]; mix[0] += w * float((k * 97 + 60) % 200 + 40); mix[1] += w * float((k * 57 + 130) % 200 + 40); mix[2] += w * float((k * 151 + 20) % 200 + 40); } for (int i = 0; i < 3; ++i) own[i] = (unsigned char)mix[i]; }
						Dot(x, y, A.z + u * (B.z - A.z) + v * (C.z - A.z), rest ? own : &b.px[size_t((py * 256 + px) * 3)], light);
					}
				}
				if (!mv.tool.empty() && mv.tool != "rope" && !rest)
				{
					const Vec l = M[HandL].at(rig.at[HandL]), h = M[HandR].at(rig.at[HandR]); const bool two = mv.tool != "hammer" && mv.tool != "sickle" && mv.tool != "bowl" && mv.tool != "bag"; const Vec d = two ? Vec{ h.x - l.x, h.y - l.y, h.z - l.z } : M[HandR].turn({ 1, 0, 0 }); const float n = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z) + 1e-6f; static const unsigned char Wood[3] = { 200, 120, 30 };
					for (int i = two ? -20 : -8; i < 80 + (two ? 40 : -45); ++i) { const Vec o = { h.x + d.x / n * float(i) * .01f, h.y + d.y / n * float(i) * .01f, h.z + d.z / n * float(i) * .01f }; const float right = -o.x * ca + o.y * sa, near_ = o.x * sa + o.y * ca, down = o.z * Cos - near_ * Sin; for (int k = 0; k < 4; ++k) Dot(int((float(c) + .5f) * float(cell) + right * scale) + k % 2, int(float(row + 1) * float(cell) - .16f * float(cell) - down * scale) + k / 2, near_ + .02f, Wood, 1); }
				}
			}
			std::printf("%2d %s %s %.1f s stride %.2f\n", row, name.c_str(), id.c_str(), double(mv.seconds), double(mv.stride)); ++row;
		}
	}
	std::ofstream o(argv[2], std::ios::binary); o << "P6\n" << W << " " << H << "\n255\n"; o.write(reinterpret_cast<const char*>(img.data()), std::streamsize(img.size())); return 0;
}
