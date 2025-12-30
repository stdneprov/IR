#pragma once
#include <string>

inline bool is_vowel(char c, size_t pos, const std::string& word);
inline int measure(const std::string& word);
inline bool ends_with(const std::string& word, const char* suffix);
inline bool ends_double_consonant(const std::string& w);

inline void step1a(std::string& word);
inline void step1b(std::string& word);
inline void step1c(std::string& word);
inline void step2(std::string& word);
inline void step3(std::string& word);
inline void step4(std::string& word);
inline void step5a(std::string& word);
inline void step5b(std::string& word);
std::string porter_stem(std::string word);