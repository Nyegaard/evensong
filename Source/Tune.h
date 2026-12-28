// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Numbers that experiments can change without building again: with EV_TUNE they come from a file, "k.bang 0.014" a line. In the plugin they are constants
#if defined (EV_TUNE)
 #include <cstdlib>
 #include <fstream>
 #include <map>
 #include <string>
namespace ev
{
inline float tuned (const std::string& key, float usual)
{
    static const std::map<std::string, float> all = [] { std::map<std::string, float> m; if (const char* f = std::getenv ("EV_TUNE")) { std::ifstream in (f); std::string k; float v; while (in >> k >> v) m[k] = v; } return m; }();
    const auto it = all.find (key); return it == all.end() ? usual : it->second;
}
}
 #define EV_NUMBER(name, value) inline const float name = ev::tuned (#name, value)
 #define EV_MEMBER(name, value) static inline const float name = ev::tuned (#name, value)
#else
 #define EV_NUMBER(name, value) inline constexpr float name = value
 #define EV_MEMBER(name, value) static constexpr float name = value
#endif
