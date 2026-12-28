#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include "../Core/Json.h"

/** How people move: data/moves.json says for each movement where hips, back, head, feet and hands go in the course of one round; here a body of any size follows it with its bones.
 *  Plain C++ without Unreal, so that tools/strip.sh can draw it in a second. Everything is in the body's own directions: x ahead, y to the left, z up; metres and degrees. */
namespace nefes
{
struct Vec { float x = 0, y = 0, z = 0; };
/** Three rows of four: where a corner of the resting model goes. */
struct Mat { std::array<float, 12> m{ 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0 }; Vec at(Vec v) const; Vec turn(Vec v) const; };

enum Bone : uint8_t { Pelvis, Spine, Chest, Neck, Head, ArmL, ForeL, HandL, ArmR, ForeR, HandR, ThighL, ShinL, FootL, ThighR, ShinR, FootR, CoatFL, CoatFR, CoatBL, CoatBR, Bones };
/** One model at rest; tools/bind.py measured it (data/beden.json). */
struct Rig
{
	std::array<Vec, Bones> at; Vec tipL, tipR; float high = 1.7f, hem = 0;
	bool read(const Json& told);
	float leg() const { return at[ThighL].z - at[FootL].z; }
};

struct Move
{
	std::string id, tool;                  // tool: what is in the hands (Life/NefesFolk.cpp)
	float seconds = 2, stride = 0;         // one round; stride: how far it carries in one round, in lengths of the leg. 0: it stays where it is
	bool once = false;                     // does not come round: held at its end
	int first = 0, rows = 0;               // where it lies in the baked table
	const Json* tracks = nullptr;
};
class Moves
{
public:
	static constexpr float Rate = 20;      // rows a second, but 56 at most: the picture card draws what lies between
	/** Keeps a copy: the data is read anew when the player changes the language. Empty when all is well, otherwise what is wrong. */
	std::string read(Json told);
	int find(std::string_view id) const;
	int rows() const { return Rows; }
	/** All rows of one body, Bones matrices each. Folk 0 to 3, -1: nobody's manner; old: bent a little. */
	std::vector<Mat> bake(const Rig& rig, int folk, bool old) const;
	std::vector<Move> list;
private:
	void bake(const Move& move, const Rig& rig, const Json& manner, bool old, Mat* out) const;
	int Rows = 0;
	Json file;
	const Json* Manners = nullptr;
};
}
