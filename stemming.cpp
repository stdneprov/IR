#include <string>
#include <cctype>
#include <cstring>
#include "tokenisation.h"
#include <iostream>
#include "stemming.h"

inline bool is_vowel(char c, size_t pos, const std::string& word) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u') return true;
    if (c == 'y' && pos > 0 && !is_vowel(word[pos - 1], pos - 1, word)) return true;
    return false;
}

inline int measure(const std::string& word) {
    int m = 0;
    bool in_vowel = false;
    for (size_t i = 0; i < word.size(); ++i) {
        bool vowel = is_vowel(word[i], i, word);
        if (vowel && !in_vowel && i > 0) {
            ++m;
        }
        in_vowel = vowel;
    }
    return m;
}

inline bool ends_with(const std::string& word, const char* suffix) {
    size_t len = std::strlen(suffix);
    return word.size() >= len && 
           word.compare(word.size() - len, len, suffix) == 0;
}

inline bool ends_double_consonant(const std::string& w) {
    if (w.size() < 2 || w[w.size()-1] != w[w.size()-2]) return false;
    char c = static_cast<char>(std::tolower(static_cast<unsigned char>(w.back())));
    return c != 'l' && c != 's' && c != 'z' && c != 'a' && c != 'e' && c != 'i' && c != 'o' && c != 'u';
}

inline void step1a(std::string& word) {
    if (ends_with(word, "sses")) {
        word.resize(word.size() - 2);
    } else if (ends_with(word, "ies")) {
        word.resize(word.size() - 2);
    } else if (ends_with(word, "s")) {
        word.pop_back();
    }
}

inline void step1b(std::string& word) {
    auto apply_step1b2 = [&](std::string stem) -> bool {
        bool has_vowel = false;
        for (size_t i = 0; i < stem.size(); ++i) {
            if (is_vowel(stem[i], i, stem)) {
                has_vowel = true;
                break;
            }
        }
        if (!has_vowel) return false;

        word = stem;

        if (ends_with(word, "at")) {
            word += 'e';
        } else if (ends_with(word, "bl")) {
            word += 'e';
        } else if (ends_with(word, "iz")) {
            word += 'e';
        } else if (ends_double_consonant(word)) {
            if (!ends_with(word, "l") && !ends_with(word, "s") && !ends_with(word, "z")) {
                word.pop_back();
            }
        } else if (measure(word) == 1 && word.size() >= 3) {
            char c1 = word[word.size()-3], c2 = word[word.size()-2], c3 = word[word.size()-1];
            if (!is_vowel(c1, 0, "x") && is_vowel(c2, 0, "x") && !is_vowel(c3, 0, "x")) {
                word += 'e';
            }
        }
        return true;
    };

    if (ends_with(word, "eed")) {
        if (measure(word.substr(0, word.size() - 3)) > 0) {
            word.resize(word.size() - 1);
        }
    } else if (ends_with(word, "ed")) {
        apply_step1b2(word.substr(0, word.size() - 2));
    } else if (ends_with(word, "ing")) {
        apply_step1b2(word.substr(0, word.size() - 3));
    }
}

inline void step1c(std::string& word) {
    if (ends_with(word, "y")) {
        std::string stem = word.substr(0, word.size() - 1);
        bool has_vowel = false;
        for (size_t i = 0; i < stem.size(); ++i) {
            if (is_vowel(stem[i], i, stem)) {
                has_vowel = true;
                break;
            }
        }
        if (has_vowel) {
            word = stem + 'i';
        }
    }
}

inline void step2(std::string& word) {
    static const std::pair<const char*, const char*> rules[] = {
        {"ational", "ate"}, {"tional", "tion"}, {"enci", "ence"}, {"anci", "ance"},
        {"izer", "ize"}, {"abli", "able"}, {"alli", "al"}, {"entli", "ent"},
        {"eli", "e"}, {"ousli", "ous"}, {"ization", "ize"}, {"ation", "ate"},
        {"ator", "ate"}, {"alism", "al"}, {"iveness", "ive"}, {"fulness", "ful"},
        {"ousness", "ous"}, {"aliti", "al"}, {"iviti", "ive"}, {"biliti", "ble"},
    };
    for (auto& [suffix, repl] : rules) {
        size_t len = std::strlen(suffix);
        if (ends_with(word, suffix)) {
            int m = measure(word.substr(0, word.size() - len));
            if (m > 0) {
                word.resize(word.size() - len);
                word += repl;
                break;
            }
        }
    }
}

inline void step3(std::string& word) {
    static const std::pair<const char*, const char*> rules[] = {
        {"icate", "ic"}, {"ative", ""}, {"alize", "al"}, {"iciti", "ic"},
        {"ical", "ic"}, {"ful", ""}, {"ness", ""},
    };
    for (auto& [suffix, repl] : rules) {
        size_t len = std::strlen(suffix);
        if (ends_with(word, suffix)) {
            int m = measure(word.substr(0, word.size() - len));
            if (m > 0) {
                word.resize(word.size() - len);
                word += repl;
                break;
            }
        }
    }
}

inline void step4(std::string& word) {
    static const char* suffixes[] = {
        "al", "ance", "ence", "er", "ic", "able", "ible", "ant", "ement",
        "ment", "ent", "ou", "ism", "ate", "iti", "ous", "ive", "ize"
    };
    for (const char* suf : suffixes) {
        size_t len = std::strlen(suf);
        if (ends_with(word, suf)) {
            int m = measure(word.substr(0, word.size() - len));
            if (m > 1) {
                word.resize(word.size() - len);
                return;
            }
        }
    }
    if (ends_with(word, "ion")) {
        size_t stem_len = word.size() - 3;
        if (stem_len >= 2) {
            char c = word[stem_len - 1];
            if ((c == 's' || c == 't') && measure(word.substr(0, stem_len)) > 1) {
                word.resize(stem_len);
            }
        }
    }
}

inline void step5a(std::string& word) {
    if (ends_with(word, "e")) {
        int m = measure(word.substr(0, word.size() - 1));
        if (m > 1) {
            word.pop_back();
        } else if (m == 1) {
            std::string stem = word.substr(0, word.size() - 1);
            if (!ends_double_consonant(stem)) {
                word.pop_back();
            }
        }
    }
}

inline void step5b(std::string& word) {
    if (word.size() >= 2 && word[word.size()-1] == 'l' && word[word.size()-2] == 'l') {
        if (measure(word) > 1) {
            word.pop_back();
        }
    }
}

std::string porter_stem(std::string word) {
    if (word.size() < 3) return word;

    // Lowercase
    lowerize(word);

    step1a(word);
    step1b(word);
    step1c(word);
    step2(word);
    step3(word);
    step4(word);
    step5a(word);
    step5b(word);

    return word;
}
