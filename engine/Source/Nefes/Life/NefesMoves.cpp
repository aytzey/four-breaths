#include "NefesMoves.h"
#include <algorithm>
#include <cmath>

namespace nefes
{
static constexpr float Deg = .01745329f;
static Vec operator+(Vec a, Vec b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
static Vec operator-(Vec a, Vec b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
static Vec operator*(Vec a, float k) { return { a.x * k, a.y * k, a.z * k }; }
static float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static Vec cross(Vec a, Vec b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
static float length(Vec a) { return std::sqrt(dot(a, a)); }
static Vec unit(Vec a, Vec otherwise = { 0, 0, 1 }) { const float l = length(a); return l > 1e-6f ? a * (1 / l) : otherwise; }
Vec Mat::turn(Vec v) const { return { m[0] * v.x + m[1] * v.y + m[2] * v.z, m[4] * v.x + m[5] * v.y + m[6] * v.z, m[8] * v.x + m[9] * v.y + m[10] * v.z }; }
Vec Mat::at(Vec v) const { return turn(v) + Vec{ m[3], m[7], m[11] }; }

/** A turn, as the three directions its axes go to. */
struct Turn
{
	Vec x{ 1, 0, 0 }, y{ 0, 1, 0 }, z{ 0, 0, 1 };
	Vec of(Vec v) const { return x * v.x + y * v.y + z * v.z; }
	Vec back(Vec v) const { return { dot(x, v), dot(y, v), dot(z, v) }; }
	Turn operator*(const Turn& t) const { return { of(t.x), of(t.y), of(t.z) }; }
	Turn inverse() const { return { { x.x, y.x, z.x }, { x.y, y.y, z.y }, { x.z, y.z, z.z } }; }
};
/** Pitch: bows ahead; yaw: looks to the left; roll: leans to the left. In degrees. */
static Turn turned(float pitch, float yaw, float roll)
{
	const float cp = std::cos(pitch * Deg), sp = std::sin(pitch * Deg), cy = std::cos(yaw * Deg), sy = std::sin(yaw * Deg), cr = std::cos(roll * Deg), sr = std::sin(roll * Deg);
	const Turn Yaw{ { cy, sy, 0 }, { -sy, cy, 0 }, { 0, 0, 1 } }, Pitch{ { cp, 0, -sp }, { 0, 1, 0 }, { sp, 0, cp } }, Roll{ { 1, 0, 0 }, { 0, cr, -sr }, { 0, sr, cr } };
	return Yaw * Pitch * Roll;
}
/** The frame of a limb: along it, and the axis its joint turns about. */
static Turn frame(Vec along, Vec axis) { const Vec x = unit(along), y = unit(axis - x * dot(axis, x), { 0, 1, 0 }); return { x, y, cross(x, y) }; }
static Mat carried(const Turn& t, Vec rest, Vec now) { const Vec o = now - t.of(rest); return { { t.x.x, t.y.x, t.z.x, o.x, t.x.y, t.y.y, t.z.y, o.y, t.x.z, t.y.z, t.z.z, o.z } }; }

bool Rig::read(const Json& told)
{
	static const char* const Names[Bones] = { "pelvis", "spine", "chest", "neck", "head", "armL", "foreL", "handL", "armR", "foreR", "handR", "thighL", "shinL", "footL", "thighR", "shinR", "footR" };
	auto Get = [&](const char* name) { const Json& j = told[name]; return Vec{ j[size_t(0)].num(), j[size_t(1)].num(), j[size_t(2)].num() }; };
	if (!told.has("pelvis")) return false;
	for (int b = 0; b < CoatFL; ++b) at[size_t(b)] = Get(Names[b]);
	tipL = Get("tipL"); tipR = Get("tipR"); high = Get("top").z; hem = Get("hem").z;
	const Vec p = at[Pelvis]; const float wide = .05f * high, z = (p.z + at[Spine].z) / 2;
	at[CoatFL] = { p.x + wide, wide, z }; at[CoatFR] = { p.x + wide, -wide, z }; at[CoatBL] = { p.x - wide, wide, z }; at[CoatBR] = { p.x - wide, -wide, z };
	return true;
}

// ---------------------------------------------------------------- the tracks
/** What a pose is made of; the names are those of data/moves.json. Lengths in legs (hip, feet) and arms (hands). */
enum Limb { Hip, Back, HeadTurn, Foot0, Foot1, Hand0, Hand1, Root, Limbs };
static const char* const LimbNames[Limbs] = { "hip", "back", "head", "footL", "footR", "handL", "handR", "root" };
static constexpr int Wide = 6;
using Pose = std::array<std::array<float, Wide>, Limbs>;
/** Which numbers of a limb change their sign in a mirror. */
static constexpr float Mirror[Limbs][Wide] = { { 1, -1, 1, 1, -1, -1 }, { 1, -1, -1 }, { 1, -1, -1 }, { 1, 1, 1, 1, 1 }, { 1, 1, 1, 1, 1 }, { 1, 1, 1, 1, 1, 1 }, { 1, 1, 1, 1, 1, 1 }, { 1, 1, 1 } };

/** The keys [time, numbers ...] of one track at a time 0 to 1. Between two keys it never goes beyond them; at a turning point it rests a moment. flip: the round is half of one, and the next half has these signs. A key whose last entry is "hit" is run into at full speed. */
static void read(const Json& keys, float t, bool round, float* out, const float* flip = nullptr)
{
	const int n = int(keys.list.size()); if (!n) return;
	auto Time = [&](int i) { const int k = ((i % n) + n) % n; return keys[size_t(k)][size_t(0)].num() + float((i - k) / n); };
	auto Value = [&](int i, int c) { const int k = ((i % n) + n) % n; const Json& v = keys[size_t(k)][size_t(c + 1)]; return v.kind == Json::Number ? v.num() * (flip && ((i - k) / n) % 2 ? flip[c] : 1.f) : 0.f; };
	auto Hits = [&](int i) { const Json& k = keys[size_t(((i % n) + n) % n)]; return !k.list.empty() && k.list.back().kind == Json::String; };
	int i = n - 1; while (i >= 0 && keys[size_t(i)][size_t(0)].num() > t) --i;
	if (!round && (i < 0 || i >= n - 1)) { for (int c = 0; c < Wide; ++c) out[c] = Value(i < 0 ? 0 : n - 1, c); return; }
	if (n == 1) { for (int c = 0; c < Wide; ++c) out[c] = Value(0, c); return; }
	const float t0 = Time(i), t1 = Time(i + 1), h = std::max(t1 - t0, 1e-4f), u = (t - t0) / h;
	for (int c = 0; c < Wide; ++c)
	{
		const float a = Value(i, c), b = Value(i + 1, c), d = (b - a) / h;
		auto Slope = [&](int k, bool in)
		{
			if (Hits(k)) return in ? d * 1.6f : 0.f;
			if (!round && (k <= 0 || k >= n - 1)) return 0.f;
			const float l = (Value(k, c) - Value(k - 1, c)) / std::max(Time(k) - Time(k - 1), 1e-4f), r = (Value(k + 1, c) - Value(k, c)) / std::max(Time(k + 1) - Time(k), 1e-4f);
			return l * r <= 0 ? 0.f : 2 * l * r / (l + r);
		};
		const float m0 = Slope(i, false) * h, m1 = Slope(i + 1, true) * h, u2 = u * u, u3 = u2 * u;
		out[c] = (2 * u3 - 3 * u2 + 1) * a + (u3 - 2 * u2 + u) * m0 + (3 * u2 - 2 * u3) * b + (u3 - u2) * m1;
	}
}
/** own: limbs that this people holds in another way in this movement. */
static Pose pose(const Move& m, float t, const Json& own)
{
	auto Track = [&](std::string_view limb) -> const Json& { const Json& o = own[limb]; return o.kind == Json::Null ? (*m.tracks)[limb] : o; };
	Pose p{}; p[Hand0] = p[Hand1] = { .08f, .10f, -.965f };
	for (int l = 0; l < Limbs; ++l)
	{
		const Json* j = &Track(LimbNames[l]); float at = t, sign = 1;
		if (j->kind == Json::String)
		{	// "footL+.5": the same as the other side, half a round later
			const size_t plus = j->text.find('+'); const std::string of = j->text.substr(0, plus);
			at = plus == std::string::npos ? t : t + std::strtof(j->text.c_str() + plus + 1, nullptr); at -= std::floor(at); sign = -1;
			j = &Track(of);
		}
		if (j->list.empty()) continue;
		// The first half of a round, and the second is its mirror: only the hips, the back and the head may do that.
		const bool half = (*m.tracks)["mirror"].yes() && l <= HeadTurn; if (half && at >= .5f) at -= .5f, sign = -1;
		read(*j, half ? at * 2 : at, !m.once, p[size_t(l)].data(), half ? Mirror[l] : nullptr);
		if (sign < 0 && l <= HeadTurn) for (int c = 0; c < Wide; ++c) p[size_t(l)][size_t(c)] *= Mirror[l][c];
	}
	return p;
}

// ---------------------------------------------------------------- the body follows
struct Limb2 { Vec Mid, End; Vec Axis; };
/** Two bones from `from` towards `to`, the joint bent to the side of `pole`. */
static Limb2 bend(Vec from, Vec to, float a, float b, Vec pole)
{
	Vec d = to - from; float l = length(d); const Vec along = unit(d, { 0, 0, -1 }); l = std::clamp(l, std::fabs(a - b) + .01f, (a + b) * .9995f);
	const Vec side = unit(pole - along * dot(pole, along), { 1, 0, 0 }); const float x = (a * a - b * b + l * l) / (2 * l), y = std::sqrt(std::max(0.f, a * a - x * x));
	return { from + along * x + side * y, from + along * l, cross(side, along) };
}
void Moves::bake(const Move& move, const Rig& rig, const Json& manner, bool old, Mat* out) const
{
	const auto& J = rig.at; const float leg = rig.leg(), calf = length(J[FootL] - J[ShinL]), thigh = length(J[ShinL] - J[ThighL]), toe = .155f * leg, heel = .06f * leg, ankle = J[FootL].z;
	const int n = move.rows - 1; const bool walks = move.stride > 0;
	const float much = (*move.tracks)["manner"].num(1);
	auto Own = [&](const char* key, size_t i, float otherwise = 0) { return manner[key][i].num(otherwise); };
	struct Panel { float ang = 0, go = 0, sideAng = 0, sideGo = 0; } panels[4];
	// Cloth needs a run-up before it swings as it always does.
	const int before = move.once ? 0 : 2 * n;
	for (int row = -before; row <= n; ++row)
	{
		const float t = move.once ? float(row) / float(n) : float(((row % n) + n) % n) / float(n), wave = t * 2 * 3.14159265f;
		Pose p = pose(move, t, manner[move.id]);
		// Breath goes through everything that lives.
		const float breaths = std::max(1.f, std::round(move.seconds / 3.4f)), breath = std::sin(wave * breaths);
		p[Back][0] -= breath * .9f; p[HeadTurn][0] += breath * .7f;
		// The manner of the people, on top of it.
		if (much > 0)
		{
			for (size_t c = 0; c < 6; ++c) p[Hip][c] += Own("hip", c) * much;
			for (size_t c = 0; c < 3; ++c) p[Back][c] += Own("back", c) * much, p[HeadTurn][c] += Own("head", c) * much;
			const float sway = std::sin(wave) * much, bob = std::fabs(std::cos(wave)) * much; p[Hip][1] += Own("sway", 0) * sway; p[Hip][5] += Own("sway", 1) * sway; p[Hip][4] += Own("sway", 2) * sway; p[Hip][2] += Own("sway", 3) * bob;
			p[Back][2] -= Own("sway", 1) * sway * .8f; p[HeadTurn][1] -= Own("sway", 2) * sway;
			for (size_t f = Foot0; f <= Foot1; ++f)
			{
				p[f][1] += Own("feet", 0) * much; if (p[f][3] < 0) p[f][3] *= 1 + Own("feet", 1) * much;
				p[f][3] += Own("feet", 2) * much * std::max(0.f, 1 - std::fabs(p[f][3]) / 30);
			}
			for (size_t h = Hand0; h <= Hand1; ++h) if (walks) p[h][0] = .08f + (p[h][0] - .08f) * Own("swing", 0, 1), p[h][1] += Own("swing", 1);
		}
		if (old) p[Back][0] += 9 * much, p[HeadTurn][0] -= 7 * much, p[Hip][2] -= .02f * much;

		// Hips and trunk.
		const Turn root = turned(p[Root][0], 0, 0) * turned(0, p[Root][3], 0), hip = turned(p[Hip][3], p[Hip][4], p[Hip][5]);
		Vec at = { J[Pelvis].x + p[Hip][0] * leg, p[Hip][1] * leg, J[Pelvis].z + p[Hip][2] * leg };
		if (const float seat = (*move.tracks)["seat"].num()) at.z = std::max(at.z, seat + J[Pelvis].z - J[ThighL].z + .055f * rig.high);
		// Feet first: nobody hovers and nobody is pulled apart.
		Vec sole[2], foot[2]; Turn tread[2];
		for (int s = 0; s < 2; ++s)
		{
			const auto& f = p[size_t(Foot0 + s)]; const float side = s ? -1.f : 1.f; const Vec rest = J[s ? FootR : FootL];
			sole[s] = { J[Pelvis].x + f[0] * leg, rest.y + side * f[1] * leg, f[2] * leg };
			const Turn yaw = turned(0, side * f[4], 0); tread[s] = yaw * turned(f[3], 0, 0);
			// It rolls over the ball of the foot, or over the heel.
			const Vec pivot = { f[3] > 0 ? toe : -heel, 0, -ankle }; foot[s] = sole[s] + yaw.of(pivot) - tread[s].of(pivot) + Vec{ 0, 0, ankle };
		}
		Turn spine, chest, neck, head, pelvis; Vec jSpine, jChest, jNeck, jHead, jThigh[2];
		auto Trunk = [&]
		{
			pelvis = hip; jSpine = at + pelvis.of(J[Spine] - J[Pelvis]); spine = pelvis * turned(p[Back][0] * .45f, p[Back][1] * .4f, p[Back][2] * .45f); jChest = jSpine + spine.of(J[Chest] - J[Spine]);
			chest = spine * turned(p[Back][0] * .55f, p[Back][1] * .6f, p[Back][2] * .55f); jNeck = jChest + chest.of(J[Neck] - J[Chest]); neck = chest * turned(p[HeadTurn][0] * .4f, p[HeadTurn][1] * .4f, p[HeadTurn][2] * .4f);
			jHead = jNeck + neck.of(J[Head] - J[Neck]); head = neck * turned(p[HeadTurn][0] * .6f, p[HeadTurn][1] * .6f, p[HeadTurn][2] * .6f);
			for (int s = 0; s < 2; ++s) jThigh[s] = at + pelvis.of(J[s ? ThighR : ThighL] - J[Pelvis]);
		};
		Trunk();
		if (!(*move.tracks)["seat"].num() && p[Root][0] == 0)
			for (int s = 0; s < 2; ++s) if (p[size_t(Foot0 + s)][2] < .02f)
			{	// a foot on the ground is reached, if need be with lower hips
				const Vec d = foot[s] - jThigh[s]; const float flat = d.x * d.x + d.y * d.y, l = (thigh + calf) * .998f; if (flat < l * l) { const float need = -std::sqrt(l * l - flat) - d.z; if (need < 0) continue; at.z -= need; Trunk(); }
			}

		Mat* M = out + size_t(std::max(row, 0)) * Bones; auto Put = [&](int b, const Turn& T, Vec now) { if (row < 0) return; const Turn r = root * T; const Vec around = { 0, p[Root][4] * leg, 0 }; Vec o = root.of(now - around) + around; o.x += p[Root][2] * leg; o.z += p[Root][1] * leg; M[b] = carried(r, J[size_t(b)], o); };
		Put(Pelvis, pelvis, at); Put(Spine, spine, jSpine); Put(Chest, chest, jChest); Put(Neck, neck, jNeck); Put(Head, head, jHead);
		// Legs: the knee looks where the foot looks.
		Vec knees[2], ends[2];
		for (int s = 0; s < 2; ++s)
		{
			const int a = s ? ThighR : ThighL; const float side = s ? -1.f : 1.f, yaw = p[Hip][4] * .5f + side * (p[size_t(Foot0 + s)][4] + 4) * .7f; const Vec pole = turned(0, yaw, 0).of({ 1, 0, .15f });
			const Limb2 l = bend(jThigh[s], foot[s], thigh, calf, pole); knees[s] = l.Mid; ends[s] = l.End;
			const Vec up = J[size_t(a + 1)] - J[size_t(a)], down = J[size_t(a + 2)] - J[size_t(a + 1)]; const Vec ax = { 0, 1, 0 };
			Put(a, frame(l.Mid - jThigh[s], l.Axis) * frame(up, ax).inverse(), jThigh[s]); Put(a + 1, frame(l.End - l.Mid, l.Axis) * frame(down, ax).inverse(), l.Mid); Put(a + 2, tread[s], l.End);
		}
		// Arms: the hand goes to its place beside the chest, the elbow hangs back and out.
		for (int s = 0; s < 2; ++s)
		{
			const int a = s ? ArmR : ArmL; const auto& h = p[size_t(Hand0 + s)]; const float side = s ? -1.f : 1.f, upper = length(J[size_t(a + 1)] - J[size_t(a)]), fore = length(J[size_t(a + 2)] - J[size_t(a + 1)]), arm = upper + fore;
			const Vec shoulder = jChest + chest.of(J[size_t(a)] - J[Chest]), hand = shoulder + chest.of({ h[0] * arm, side * h[1] * arm, h[2] * arm }), along = unit(hand - shoulder);
			Vec pole = chest.of({ -.75f, side * .45f, -.55f }); pole = unit(pole - along * dot(pole, along)); const float w = h[3] * Deg * side; pole = pole * std::cos(w) + cross(along, pole) * std::sin(w);
			const Limb2 l = bend(shoulder, hand, upper, fore, pole); const Vec up = J[size_t(a + 1)] - J[size_t(a)], down = J[size_t(a + 2)] - J[size_t(a + 1)], last = (s ? rig.tipR : rig.tipL) - J[size_t(a + 2)], ax = { 0, -1, 0 };
			const Turn low = frame(l.End - l.Mid, l.Axis); Put(a, frame(l.Mid - shoulder, l.Axis) * frame(up, ax).inverse(), shoulder); Put(a + 1, low * frame(down, ax).inverse(), l.Mid);
			// the wrist: the hand bent up, and the palm turned from the thigh to the ground
			const float b = h[4] * Deg, r = h[5] * Deg * side; const Vec g = low.x * std::cos(b) - low.z * std::sin(b), y = low.y * std::cos(r) + low.z * std::sin(r); Put(a + 2, frame(g, y) * frame(last, ax).inverse(), l.End);
		}
		// The coat hangs down; legs push it, and it swings after them.
		const float coat = std::max(rig.hem > 0 ? J[CoatFL].z - rig.hem : .8f * leg, .1f), dt = std::min(move.seconds / float(n), .1f); const Turn ahead = turned(0, p[Hip][4], 0);
		for (int c = 0; c < 4; ++c)
		{
			const bool front = c < 2; const int s = c & 1; const float side = s ? -1.f : 1.f; const Vec pivot = at + pelvis.of(J[size_t(CoatFL + c)] - J[Pelvis]); float push = front ? -90.f : 90.f, wide = 0;
			for (int k = 0; k < 2; ++k)
			{	// the knee and, behind, the calf of this leg; the other one pulls half
				Vec d = ahead.back(knees[k] - jThigh[k]); float a = std::atan2(d.x, std::max(-d.z, .02f)) / Deg;
				if (!front) { const float part = std::clamp((coat - thigh) / calf, 0.f, 1.f); d = ahead.back(knees[k] + (ends[k] - knees[k]) * part - jThigh[k]); a = std::min(a, std::atan2(d.x, std::max(-d.z, .02f)) / Deg); }
				if (k == s) wide = std::atan2(ahead.back(knees[k] - jThigh[k]).y * side, std::max(-d.z, .1f)) / Deg; else a *= .55f;
				push = front ? std::max(push, a) : std::min(push, a);
			}
			// Cloth that finds no room lies down and gathers in folds: behind, on the ground or the seat; in front, over the thighs.
			const float room = std::max(pivot.z - (*move.tracks)["seat"].num() - .01f, .02f), lies = !front && p[Root][0] == 0 && room < coat ? std::min(std::acos(room / coat) / Deg, 62.f) : 0.f;
			Panel& q = panels[c]; const float to = front ? std::clamp(push * (.6f + .32f * std::clamp((push - 60) / 20, 0.f, 1.f)), 0.f, 80.f) : std::clamp(std::min(push, -lies), -75.f, 0.f), out_ = std::clamp(wide, 0.f, 60.f) * .8f;
			for (int k = 0; k < 4; ++k) { q.go += ((to - q.ang) * 110 - q.go * 11) * dt / 4; q.ang += q.go * dt / 4; q.sideGo += ((out_ - q.sideAng) * 110 - q.sideGo * 11) * dt / 4; q.sideAng += q.sideGo * dt / 4; }
			if (front ? q.ang < to : q.ang > to) q.ang += (to - q.ang) * .7f;      // never through the leg
			Put(CoatFL + c, ahead * turned(-q.ang, 0, 0) * turned(0, 0, -side * q.sideAng), pivot);
			if (row < 0) continue;
			const float sits = std::clamp((std::fabs(q.ang) - 48) / 25, 0.f, 1.f), longer = front ? 1 - .36f * sits : lies > 0 ? std::clamp(room / (coat * std::max(std::cos(q.ang * Deg), .2f)), .42f, 1.f) : 1.f, wider = p[Root][0] != 0 ? .72f : 1 - .22f * sits;
			Mat& m = M[CoatFL + c]; const Vec at0 = J[size_t(CoatFL + c)]; for (size_t r = 0; r < 3; ++r) { float* v = &m.m[r * 4]; const float k[3] = { wider, wider, longer }; v[3] += v[0] * at0.x * (1 - k[0]) + v[1] * at0.y * (1 - k[1]) + v[2] * at0.z * (1 - k[2]); for (int x = 0; x < 3; ++x) v[x] *= k[x]; }
		}
	}
}

std::string Moves::read(Json told)
{
	file = std::move(told);
	list.clear(); Rows = 0; Manners = &file["manners"];
	for (const auto& [id, j] : file["moves"].fields)
	{
		Move m; m.id = id; m.tool = j["tool"].str(); m.seconds = std::clamp(j["seconds"].num(2), .2f, 20.f); m.stride = j["stride"].num(); m.once = j["once"].yes(); m.tracks = &j; m.first = Rows; m.rows = std::min(int(std::lround(m.seconds * Rate)), 56) + 1; Rows += m.rows; list.push_back(m);
		for (const auto& [limb, keys] : j.fields)
		{
			const auto l = std::find(LimbNames, LimbNames + Limbs, limb); if (l == LimbNames + Limbs || keys.kind == Json::String) continue;
			for (size_t k = 0; k < keys.list.size(); ++k) if (keys[k].list.size() < 2 || (k && keys[k][size_t(0)].num() <= keys[k - 1][size_t(0)].num())) return id + ": " + limb + ", key " + std::to_string(k);
		}
	}
	return list.empty() ? "no moves" : "";
}
int Moves::find(std::string_view id) const { for (size_t i = 0; i < list.size(); ++i) if (list[i].id == id) return int(i); return -1; }
std::vector<Mat> Moves::bake(const Rig& rig, int folk, bool old) const
{
	static const char* const Folks[] = { "kor", "akar", "kaya", "esin" }; std::vector<Mat> out(size_t(Rows) * Bones);
	for (const Move& m : list) bake(m, rig, (*Manners)[folk >= 0 && folk < 4 ? Folks[folk] : ""], old, out.data() + size_t(m.first) * Bones);
	return out;
}
}
