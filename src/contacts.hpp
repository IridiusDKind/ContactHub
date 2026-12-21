#pragma once
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

using json = nlohmann::json;
struct Error {
    int code;
    std::string message;
};

std::string field(const json &row, std::string key, size_t limit);
void validate(const json &row);
std::vector<std::string> numbers(const json &row);
json preview(const json &rows, const json &existing);
json readFile(const std::string &format, const std::string &text);
std::string writeFile(const std::string &format, const json &rows,
                      const std::vector<std::string> &keys);
std::string qrCode(const json &contact);
json examples();
