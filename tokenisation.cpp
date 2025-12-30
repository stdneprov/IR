#include <vector>
#include <string>
#include <cctype>
#include <cstring>
#include "tokenisation.h"

void lowerize(std::string &s) {
    for (int i = 0; i < s.size(); ++i) {
        s[i] = std::tolower(s[i]);
    }
}

bool iequals(const std::string& a, const std::string& b) {
    return a.size() == b.size() &&
        std::equal(a.begin(), a.end(), b.begin(),
            [](char ca, char cb) {
                return std::tolower(static_cast<unsigned char>(ca)) ==
                        std::tolower(static_cast<unsigned char>(cb));
            });
}

bool hasClass(const std::string& classesStr, const char* targetClass) {
    size_t len = std::strlen(targetClass);
    size_t pos = 0;
    while ((pos = classesStr.find(targetClass, pos)) != std::string::npos) {
        bool leftOk = (pos == 0) || std::isspace(static_cast<unsigned char>(classesStr[pos - 1]));
        bool rightOk = (pos + len == classesStr.size()) ||
                    std::isspace(static_cast<unsigned char>(classesStr[pos + len]));
        if (leftOk && rightOk) {
            return true;
        }
        ++pos;
    }
    return false;
}

size_t findSectionWithClasses(const std::string& html, size_t startPos = 0) {
    for (size_t i = startPos; i + 8 < html.size(); ++i) {
        if (html[i] == '<') {
            size_t j = i + 1;
            while (j < html.size() && std::isspace(static_cast<unsigned char>(html[j]))) ++j;

            if (j + 7 <= html.size() && iequals(html.substr(j, 7), "section")) {
                size_t tagEnd = html.find('>', j + 7);
                if (tagEnd == std::string::npos) break;

                std::string tagContent = html.substr(j + 7, tagEnd - (j + 7));
                lowerize(tagContent);

                size_t classPos = tagContent.find("class=");
                if (classPos != std::string::npos) {
                    size_t eqPos = classPos + 6;
                    while (eqPos < tagContent.size() && std::isspace(tagContent[eqPos])) ++eqPos;
                    if (eqPos < tagContent.size() && (tagContent[eqPos] == '"' || tagContent[eqPos] == '\'')) {
                        char quote = tagContent[eqPos];
                        size_t startClass = eqPos + 1;
                        size_t endClass = tagContent.find(quote, startClass);
                        if (endClass != std::string::npos) {
                            std::string classes = tagContent.substr(startClass, endClass - startClass);
                            if (hasClass(classes, "body") && hasClass(classes, "main-article-body")) {
                                return i;
                            }
                        }
                    }
                }
            }
        }
    }
    return std::string::npos;
}

size_t findClosingSection(const std::string& html, size_t startPos) {
    int depth = 0;
    for (size_t i = startPos; i + 8 < html.size(); ++i) {
        if (html[i] == '<') {
            if (i + 8 < html.size() && iequals(html.substr(i + 1, 7), "section")) {
                if (i + 8 == html.size() || 
                    std::isspace(static_cast<unsigned char>(html[i + 8])) ||
                    html[i + 8] == '>' || html[i + 8] == '/') {
                    depth++;
                }
            }
            
            else if (i + 9 < html.size() && iequals(html.substr(i + 2, 7), "section")) {
                if (i + 9 < html.size() && html[i + 9] == '>') {
                    if (depth == 0) return i;
                    depth--;
                }
            }
        }
    }
    return std::string::npos;
}

std::vector<std::string> tokenize(const std::string& rawHtml) {
    std::vector<std::string> tokens;

    size_t sectionStart = findSectionWithClasses(rawHtml);
    if (sectionStart == std::string::npos) {
        return tokens;
    }

    size_t openTagEnd = rawHtml.find('>', sectionStart);
    if (openTagEnd == std::string::npos) {
        return tokens;
    }
    size_t contentStart = openTagEnd + 1;

    size_t contentEnd = findClosingSection(rawHtml, contentStart);
    if (contentEnd == std::string::npos) {
        contentEnd = rawHtml.size();
    }

    std::string_view content(rawHtml.data() + contentStart, contentEnd - contentStart);

    std::string cleanText;
    bool inTag = false;
    bool inComment = false;
    size_t i = 0;

    while (i < content.size()) {
        char c = content[i];

        if (!inTag && !inComment && i + 3 < content.size() &&
            content.substr(i, 4) == "<!--") {
            inComment = true;
            i += 4;
            continue;
        }
        if (inComment && i + 2 < content.size() &&
            content.substr(i, 3) == "-->") {
            inComment = false;
            i += 3;
            continue;
        }
        if (inComment) {
            ++i;
            continue;
        }

        if (c == '<') {
            inTag = true;

            if (i + 6 < content.size()) {
                std::string_view next8 = content.substr(i, 8);
                std::string tag8(next8);
                lowerize(tag8);

                size_t start = 1;
                while (start < tag8.size() && std::isspace(tag8[start])) ++start;

                if (start + 6 <= tag8.size() && tag8.substr(start, 6) == "script") {
                    size_t endPos = content.find("</script>", i + 7);
                    if (endPos != std::string_view::npos) {
                        i = endPos + 9;
                        inTag = false;
                        continue;
                    }
                } else if (start + 5 <= tag8.size() && tag8.substr(start, 5) == "style") {
                    size_t endPos = content.find("</style>", i + 7);
                    if (endPos != std::string_view::npos) {
                        i = endPos + 8;
                        inTag = false;
                        continue;
                    }
                }
            }
        }

        if (inTag) {
            if (c == '>') {
                inTag = false;
            }
            ++i;
            continue;
        }
        cleanText += c;
        ++i;
    }

    std::string token;
    for (char c : cleanText) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            token += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        } else {
            if (!token.empty()) {
                tokens.push_back(std::move(token));
                token.clear();
            }
        }
    }
    if (!token.empty()) {
        tokens.push_back(std::move(token));
    }

    return tokens;
}