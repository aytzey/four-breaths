#pragma once
#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nefes
{
/** A small JSON tree. Reading what is not there gives an empty value, so data files may leave things out. */
struct Json
{
	enum Kind { Null, Bool, Number, String, Array, Object } kind = Null;
	double number = 0;
	std::string text;
	std::vector<Json> list;
	std::vector<std::pair<std::string, Json>> fields;

	Json() = default;
	Json(double n) : kind(Number), number(n) {}
	Json(int n) : kind(Number), number(n) {}
	Json(bool b) : kind(Bool), number(b) {}
	Json(std::string s) : kind(String), text(std::move(s)) {}
	Json(const char* s) : kind(String), text(s) {}
	static Json array() { Json j; j.kind = Array; return j; }
	static Json object() { Json j; j.kind = Object; return j; }

	const Json& operator[](std::string_view key) const;
	const Json& operator[](size_t i) const;
	size_t size() const { return kind == Object ? fields.size() : list.size(); }
	bool has(std::string_view key) const { return (*this)[key].kind != Null; }
	/** Within what the type can hold, whatever a damaged file says. */
	float num(float otherwise = 0) const { return kind == Number || kind == Bool ? float(std::clamp(number, -1e9, 1e9)) : otherwise; }
	int whole(int otherwise = 0) const { return kind == Number || kind == Bool ? int(std::clamp(number, -2147483648., 2147483647.)) : otherwise; }
	bool yes(bool otherwise = false) const { return kind == Null ? otherwise : number != 0; }
	const std::string& str() const { return text; }
	Json& set(std::string key, Json value);
	Json& push(Json value);
	std::string write() const;

	/** Empty `error` means it was read well; otherwise it says what and on which line. */
	static Json parse(std::string_view source, std::string& error);
};
}
