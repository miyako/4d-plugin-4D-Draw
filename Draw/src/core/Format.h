// Display formats of references and coordinates.
#pragma once
#include <cstdint>
#include <string>

namespace dr {

std::string formatValue(double value, const std::string& format);         // 4D numeric format; "" = general
std::string formatDate(int year, int month, int day, const std::string& name);
std::string formatTime(std::int64_t seconds, const std::string& name);
bool isDateFormat(const std::string&);
bool isTimeFormat(const std::string&);
// Numbers 1-18 are general numbers, 19 and up the date and time names. Others are returned unchanged.
std::string canonicalFormat(const std::string&);
const char* const* formatNames(int& count);                               // from number 19

std::string measure(double value, bool fractions, int divisions);         // a ruler value: 3.125 or 3 1/8

}  // namespace dr
