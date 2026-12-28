#include "Json.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace nefes
{
static const Json Nothing;

const Json& Json::operator[](std::string_view key) const
{
	for (const auto& [k, v] : fields)
		if (k == key) return v;
	return Nothing;
}
const Json& Json::operator[](size_t i) const { return i < list.size() ? list[i] : Nothing; }
Json& Json::set(std::string key, Json value)
{
	kind = Object;
	for (auto& [k, v] : fields)
		if (k == key) { v = std::move(value); return *this; }
	fields.emplace_back(std::move(key), std::move(value));
	return *this;
}
Json& Json::push(Json value) { kind = Array; list.push_back(std::move(value)); return *this; }

static void quote(const std::string& s, std::string& out)
{
	out += '"';
	for (char c : s)
	{
		if (c == '"' || c == '\\') out += '\\', out += c;
		else if (c == '\n') out += "\\n";
		else if (c == '\t') out += "\\t";
		else if (static_cast<unsigned char>(c) < 32) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); out += b; }
		else out += c;
	}
	out += '"';
}
static void put(const Json& j, std::string& out)
{
	char b[40];
	switch (j.kind)
	{
	case Json::Null: out += "null"; break;
	case Json::Bool: out += j.number != 0 ? "true" : "false"; break;
	case Json::Number:
		if (!std::isfinite(j.number)) { out += "0"; break; }
		std::snprintf(b, sizeof b, j.number == std::floor(j.number) && std::fabs(j.number) < 1e15 ? "%.0f" : "%.9g", j.number);
		if (std::strtod(b, nullptr) != j.number) std::snprintf(b, sizeof b, "%.17g", j.number);      // reads back as the very same number
		out += b;
		break;
	case Json::String: quote(j.text, out); break;
	case Json::Array:
		out += '[';
		for (size_t i = 0; i < j.list.size(); ++i) { if (i) out += ','; put(j.list[i], out); }
		out += ']';
		break;
	case Json::Object:
		out += '{';
		for (size_t i = 0; i < j.fields.size(); ++i) { if (i) out += ','; quote(j.fields[i].first, out); out += ':'; put(j.fields[i].second, out); }
		out += '}';
		break;
	}
}
std::string Json::write() const { std::string s; put(*this, s); return s; }

namespace
{
struct Reader
{
	std::string_view s;
	size_t at = 0;
	int deep = 0;
	std::string error;

	void fail(const char* why)
	{
		if (!error.empty()) return;
		int line = 1;
		for (size_t i = 0; i < at && i < s.size(); ++i) line += s[i] == '\n';
		error = "line " + std::to_string(line) + ": " + why;
	}
	void skip() { while (at < s.size() && (s[at] == ' ' || s[at] == '\n' || s[at] == '\t' || s[at] == '\r')) ++at; }
	bool take(char c) { skip(); if (at < s.size() && s[at] == c) { ++at; return true; } return false; }
	void utf8(unsigned c, std::string& o)
	{
		if (c < 0x80) o += char(c);
		else if (c < 0x800) o += char(0xC0 | c >> 6), o += char(0x80 | (c & 63));
		else if (c < 0x10000) o += char(0xE0 | c >> 12), o += char(0x80 | (c >> 6 & 63)), o += char(0x80 | (c & 63));
		else o += char(0xF0 | c >> 18), o += char(0x80 | (c >> 12 & 63)), o += char(0x80 | (c >> 6 & 63)), o += char(0x80 | (c & 63));
	}
	unsigned hex()
	{
		unsigned v = 0;
		for (int i = 0; i < 4; ++i)
		{
			char c = at < s.size() ? s[at++] : 'x';
			v = v * 16 + (c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : (fail("bad \\u"), 0));
		}
		return v;
	}
	std::string string()
	{
		std::string o;
		++at;
		while (at < s.size() && s[at] != '"')
		{
			char c = s[at++];
			if (c != '\\') { o += c; continue; }
			c = at < s.size() ? s[at++] : 0;
			if (c == 'u')
			{
				unsigned v = hex();
				if (v >= 0xD800 && v < 0xDC00 && at + 1 < s.size() && s[at] == '\\' && s[at + 1] == 'u') at += 2, v = 0x10000 + ((v - 0xD800) << 10) + (hex() - 0xDC00);
				utf8(v, o);
			}
			else o += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'b' ? '\b' : c == 'f' ? '\f' : c;
		}
		if (at >= s.size()) fail("a string without an end");
		++at;
		return o;
	}
	Json value()
	{
		Json j;
		skip();
		if (at >= s.size()) { fail("something is missing"); return j; }
		if (++deep > 64) { fail("nested too deep"); return j; }
		const char c = s[at];
		if (c == '{')
		{
			++at; j.kind = Json::Object;
			if (!take('}'))
			{
				do
				{
					skip();
					if (at >= s.size() || s[at] != '"') { fail("a name was expected"); break; }
					std::string k = string();
					if (!take(':')) { fail("':' was expected"); break; }
					j.fields.emplace_back(std::move(k), value());
				} while (error.empty() && take(','));
				if (error.empty() && !take('}')) fail("'}' or ',' was expected");
			}
		}
		else if (c == '[')
		{
			++at; j.kind = Json::Array;
			if (!take(']'))
			{
				do j.list.push_back(value()); while (error.empty() && take(','));
				if (error.empty() && !take(']')) fail("']' or ',' was expected");
			}
		}
		else if (c == '"') j = Json(string());
		else if (s.substr(at, 4) == "true") at += 4, j = Json(true);
		else if (s.substr(at, 5) == "false") at += 5, j = Json(false);
		else if (s.substr(at, 4) == "null") at += 4;
		else
		{
			size_t e = at;
			while (e < s.size() && (std::string_view("+-.eE").find(s[e]) != std::string_view::npos || (s[e] >= '0' && s[e] <= '9'))) ++e;
			if (e == at) { fail("not a value"); return j; }
			j = Json(std::strtod(std::string(s.substr(at, e - at)).c_str(), nullptr));
			at = e;
		}
		--deep;
		return j;
	}
};
}
Json Json::parse(std::string_view source, std::string& error)
{
	Reader r{ source };
	Json j = r.value();
	r.skip();
	if (r.error.empty() && r.at != source.size()) r.fail("something follows the end");
	error = r.error;
	return j;
}
}
