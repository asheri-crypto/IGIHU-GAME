// IGIHU - a small JSON parser (recursive descent) used to load all game data.
// Values form a tree: objects are kept in a std::map, arrays in a std::vector.
#pragma once
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace ig {

class Json {
 public:
  enum class Type { Null, Bool, Number, String, Array, Object };

  Json() = default;
  static Json parseFile(const std::string& path) {
    std::ifstream f(path);
    if (!f) throw std::runtime_error("cannot open " + path);
    std::stringstream ss; ss << f.rdbuf();
    return parse(ss.str());
  }
  static Json parse(const std::string& text) {
    size_t i = 0; Json j = parseValue(text, i); skipWs(text, i);
    if (i != text.size()) fail(text, i, "trailing characters");
    return j;
  }

  Type type() const { return type_; }
  bool isNull() const { return type_ == Type::Null; }
  bool has(const std::string& k) const { return type_ == Type::Object && obj_.count(k); }
  const Json& operator[](const std::string& k) const {
    static const Json null;
    auto it = obj_.find(k); return it == obj_.end() ? null : it->second;
  }
  const Json& operator[](size_t i) const { static const Json null; return i < arr_.size() ? arr_[i] : null; }
  size_t size() const { return type_ == Type::Array ? arr_.size() : obj_.size(); }
  const std::vector<Json>& items() const { return arr_; }
  const std::map<std::string, Json>& fields() const { return obj_; }

  std::string str(const std::string& def = "") const { return type_ == Type::String ? str_ : def; }
  double num(double def = 0) const { return type_ == Type::Number ? num_ : def; }
  float f(float def = 0) const { return float(num(def)); }
  int i(int def = 0) const { return int(num(def)); }
  bool b(bool def = false) const { return type_ == Type::Bool ? bool_ : def; }

 private:
  Type type_ = Type::Null;
  bool bool_ = false;
  double num_ = 0;
  std::string str_;
  std::vector<Json> arr_;
  std::map<std::string, Json> obj_;

  [[noreturn]] static void fail(const std::string& t, size_t i, const char* msg) {
    size_t line = 1; for (size_t k = 0; k < i && k < t.size(); k++) if (t[k] == '\n') line++;
    throw std::runtime_error(std::string("JSON error line ") + std::to_string(line) + ": " + msg);
  }
  static void skipWs(const std::string& t, size_t& i) {
    while (i < t.size()) {
      if (std::isspace(static_cast<unsigned char>(t[i]))) i++;
      else if (t.compare(i, 2, "//") == 0) { while (i < t.size() && t[i] != '\n') i++; }  // allow comments
      else break;
    }
  }
  static Json parseValue(const std::string& t, size_t& i) {
    skipWs(t, i);
    if (i >= t.size()) fail(t, i, "unexpected end");
    char c = t[i];
    if (c == '{') return parseObject(t, i);
    if (c == '[') return parseArray(t, i);
    if (c == '"') { Json j; j.type_ = Type::String; j.str_ = parseString(t, i); return j; }
    if (t.compare(i, 4, "true") == 0) { i += 4; Json j; j.type_ = Type::Bool; j.bool_ = true; return j; }
    if (t.compare(i, 5, "false") == 0) { i += 5; Json j; j.type_ = Type::Bool; return j; }
    if (t.compare(i, 4, "null") == 0) { i += 4; return Json(); }
    if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
      char* end = nullptr; double v = std::strtod(t.c_str() + i, &end);
      i = size_t(end - t.c_str()); Json j; j.type_ = Type::Number; j.num_ = v; return j;
    }
    fail(t, i, "unexpected character");
  }
  static std::string parseString(const std::string& t, size_t& i) {
    std::string out; i++;  // opening quote
    while (i < t.size() && t[i] != '"') {
      if (t[i] == '\\' && i + 1 < t.size()) {
        char e = t[++i];
        switch (e) {
          case 'n': out += '\n'; break; case 't': out += '\t'; break;
          case '"': out += '"'; break; case '\\': out += '\\'; break; case '/': out += '/'; break;
          default: out += e;
        }
        i++;
      } else out += t[i++];
    }
    if (i >= t.size()) fail(t, i, "unterminated string");
    i++;
    return out;
  }
  static Json parseArray(const std::string& t, size_t& i) {
    Json j; j.type_ = Type::Array; i++;
    skipWs(t, i);
    if (i < t.size() && t[i] == ']') { i++; return j; }
    while (true) {
      j.arr_.push_back(parseValue(t, i)); skipWs(t, i);
      if (i < t.size() && t[i] == ',') { i++; skipWs(t, i); if (i < t.size() && t[i] == ']') { i++; return j; } continue; }
      if (i < t.size() && t[i] == ']') { i++; return j; }
      fail(t, i, "expected , or ]");
    }
  }
  static Json parseObject(const std::string& t, size_t& i) {
    Json j; j.type_ = Type::Object; i++;
    skipWs(t, i);
    if (i < t.size() && t[i] == '}') { i++; return j; }
    while (true) {
      skipWs(t, i);
      if (i >= t.size() || t[i] != '"') fail(t, i, "expected key");
      std::string k = parseString(t, i); skipWs(t, i);
      if (i >= t.size() || t[i] != ':') fail(t, i, "expected :");
      i++;
      j.obj_[k] = parseValue(t, i); skipWs(t, i);
      if (i < t.size() && t[i] == ',') { i++; skipWs(t, i); if (i < t.size() && t[i] == '}') { i++; return j; } continue; }
      if (i < t.size() && t[i] == '}') { i++; return j; }
      fail(t, i, "expected , or }");
    }
  }
};

}  // namespace ig
