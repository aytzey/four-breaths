#pragma once
#include "../Town.h"
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

inline std::atomic<int> Wrong = 0;
#define WANT(x) do { if (!(x)) { std::printf("%s:%d: %s\n", __FILE__, __LINE__, #x); ++Wrong; } } while (0)

inline nefes::Defs readData(const char* folder)
{
	nefes::Defs d;
	for (const auto& f : std::filesystem::directory_iterator(folder))
		if (f.path().extension() == ".json") { std::ifstream in(f.path()); std::stringstream s; s << in.rdbuf(); d.add(f.path().stem().string(), s.str()); }
	d.finish();
	return d;
}
