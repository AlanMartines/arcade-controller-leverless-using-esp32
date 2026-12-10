// JSON mínimo, só para os testes (lê firmware/test/vetores/*.json): objetos,
// listas, textos sem escapes exóticos, números inteiros, true/false/null.
#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

struct Json {
  enum Type { Null, Bool, Num, Str, Arr, Obj } type = Null;
  bool b = false;
  long long n = 0;
  std::string s;
  std::vector<Json> a;
  std::map<std::string, Json> o;

  const Json& operator[](const char* k) const {
    static const Json kNull;
    auto it = o.find(k);
    return it == o.end() ? kNull : it->second;
  }
  const Json& operator[](size_t i) const {
    static const Json kNull;
    return i < a.size() ? a[i] : kNull;
  }
  bool has(const char* k) const { return o.count(k) != 0; }
  size_t size() const { return type == Arr ? a.size() : o.size(); }
  long long num() const { return type == Bool ? (b ? 1 : 0) : n; }
};

class JsonParser {
 public:
  explicit JsonParser(const std::string& t) : t_(t) {}
  bool parse(Json& out) {
    ws();
    if (!value(out)) return false;
    ws();
    return p_ == t_.size();
  }

 private:
  void ws() {
    while (p_ < t_.size() && strchr(" \t\r\n", t_[p_])) ++p_;
  }
  bool lit(const char* w) {
    const size_t l = strlen(w);
    if (t_.compare(p_, l, w) != 0) return false;
    p_ += l;
    return true;
  }
  bool str(std::string& s) {
    if (t_[p_] != '"') return false;
    ++p_;
    while (p_ < t_.size() && t_[p_] != '"') {
      if (t_[p_] == '\\') {
        ++p_;
        if (p_ >= t_.size()) return false;
        const char c = t_[p_];
        s += c == 'n' ? '\n' : c == 't' ? '\t' : c;
      } else {
        s += t_[p_];
      }
      ++p_;
    }
    if (p_ >= t_.size()) return false;
    ++p_;
    return true;
  }
  bool value(Json& v) {
    if (p_ >= t_.size()) return false;
    const char c = t_[p_];
    if (c == '{') {
      v.type = Json::Obj;
      ++p_;
      ws();
      if (t_[p_] == '}') return ++p_, true;
      for (;;) {
        ws();
        std::string k;
        if (!str(k)) return false;
        ws();
        if (t_[p_++] != ':') return false;
        ws();
        if (!value(v.o[k])) return false;
        ws();
        if (t_[p_] == ',') {
          ++p_;
          continue;
        }
        if (t_[p_] == '}') return ++p_, true;
        return false;
      }
    }
    if (c == '[') {
      v.type = Json::Arr;
      ++p_;
      ws();
      if (t_[p_] == ']') return ++p_, true;
      for (;;) {
        ws();
        v.a.emplace_back();
        if (!value(v.a.back())) return false;
        ws();
        if (t_[p_] == ',') {
          ++p_;
          continue;
        }
        if (t_[p_] == ']') return ++p_, true;
        return false;
      }
    }
    if (c == '"') {
      v.type = Json::Str;
      return str(v.s);
    }
    if (lit("true")) {
      v.type = Json::Bool;
      v.b = true;
      return true;
    }
    if (lit("false")) {
      v.type = Json::Bool;
      return true;
    }
    if (lit("null")) return true;
    char* end = nullptr;
    v.n = strtoll(t_.c_str() + p_, &end, 10);
    if (end == t_.c_str() + p_) return false;
    v.type = Json::Num;
    p_ = static_cast<size_t>(end - t_.c_str());
    return true;
  }

  const std::string& t_;
  size_t p_ = 0;
};

inline bool readFile(const char* path, std::string& out) {
  FILE* f = fopen(path, "rb");
  if (!f) return false;
  char buf[4096];
  size_t n;
  while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
  fclose(f);
  return true;
}

inline std::vector<uint8_t> hexBytes(const std::string& h) {
  std::vector<uint8_t> v;
  for (size_t i = 0; i + 1 < h.size(); i += 2)
    v.push_back(static_cast<uint8_t>(strtoul(h.substr(i, 2).c_str(), nullptr, 16)));
  return v;
}
