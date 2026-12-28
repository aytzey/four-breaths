#ifdef NEFES_TESTS
#include "Test.h"
#include "../Craft.h"
#include "../Stroke.h"
#include <cmath>
using namespace nefes;

/** Strokes drawn at the bench: every technique has one, a shaking hand passes, another shape does not. */
int main(int, char** a)
{
	Defs d = readData(a[1]);
	Craft c;
	c.read(d);
	for (const Technique& t : c.techniques) if (shapeOf(d.file("strokes")[t.id].str()) == Shape::None) std::printf("%s: no stroke\n", t.id.c_str()), ++Wrong;
	for (int e = 0; e < 4; ++e)                                  // the four of a breath all differ, so that none is taken for another
		for (const Technique& t : c.techniques) for (const Technique& u : c.techniques)
			if (&t < &u && int(t.element) == e && int(u.element) == e && t.opens == Union::None && u.opens == Union::None) WANT(d.file("strokes")[t.id].str() != d.file("strokes")[u.id].str());

	Dice dice(11);
	int right[5] = {}, line = 0, circle = 0;
	for (int round = 0; round < 300; ++round)
		for (int s = 1; s < 5; ++s)
		{
			// Turned, stretched, shaking, from slow and quick mice; a circle is seldom closed.
			const float turn = dice.between(-3.14f, 3.14f), wide = dice.between(30, 150), flat = dice.between(.5f, 1.1f), shake = wide / 40;
			const std::vector<Spot> e = example(Shape(s), 14 + dice.below(60));
			std::vector<Spot> p;
			float dx = 0, dy = 0;
			for (size_t i = 0; i < size_t(float(e.size()) * (s == 2 ? dice.between(.86f, 1) : 1)); ++i)
			{
				dx = dx * .8f + dice.between(-shake, shake); dy = dy * .8f + dice.between(-shake, shake);
				const float x = e[i].x * wide, y = e[i].y * wide * flat;
				p.push_back({ x * std::cos(turn) - y * std::sin(turn) + dx, x * std::sin(turn) + y * std::cos(turn) + dy });
			}
			right[s] += passesFor(Shape(s), p);
			line += s != 1 && passesFor(Shape::Line, p); circle += s != 2 && passesFor(Shape::Circle, p);
		}
	std::printf("of 300 strokes pass: line %d, circle %d, wave %d, zigzag %d\n", right[1], right[2], right[3], right[4]);
	for (int s = 1; s < 5; ++s) WANT(right[s] >= 270);
	WANT(line == 0); WANT(circle == 0);
	// Nothing drawn, a click, and a scribble on one spot are no stroke.
	for (const std::vector<Spot>& p : { std::vector<Spot>{}, std::vector<Spot>{ { 3, 3 } }, std::vector<Spot>{ { 3, 3 }, { 3, 3 } } }) { WANT(looksLike(p) == Shape::None); for (int s = 1; s < 5; ++s) WANT(!passesFor(Shape(s), p)); }
	return Wrong != 0;
}
#endif
