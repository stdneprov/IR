#pragma once
#include <vector>
#include <string>

void lowerize(std::string &s);
bool iequals(const std::string& a, const std::string& b);
bool hasClass(const std::string& classesStr, const char* targetClass);
size_t findSectionWithClasses(const std::string& html, size_t startPos);
size_t findClosingSection(const std::string& html, size_t startPos);
std::vector<std::string> tokenize(const std::string& rawHtml);