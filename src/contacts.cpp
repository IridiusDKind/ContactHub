#include "contacts.hpp"
#include <algorithm>
#include <set>
using namespace std;

string field(const json &row, string key, size_t limit) {
    string s = row.value(key, "");
    size_t length = count_if(s.begin(), s.end(), [](unsigned char c) { return (c & 192) != 128; });
    if (length > limit || s.find('\0') != string::npos)
        throw Error{400, "Проверьте поле " + key};
    return s;
}

// Убираем знаки форматирования и приводим российские номера к одному виду.
string normalize(string phone) {
    string result;
    for (char c : phone)
        if (c >= '0' && c <= '9')
            result += c;
    if (result.size() == 11 && result[0] == '8')
        result[0] = '7';
    return result;
}
vector<string> numbers(const json &row) {
    vector<string> result;
    for (string key : {"phone", "extra"}) {
        string number = normalize(row.value(key, ""));
        if (!number.empty())
            result.push_back(number);
    }
    return result;
}

void validate(const json &row) {
    if (field(row, "name", 120).find_first_not_of(" \t\r\n") == string::npos)
        throw Error{400, "Укажите имя"};
    for (string key : {"phone", "extra", "whatsapp"}) {
        string s = field(row, key, 40);
        if (s.empty())
            continue;
        size_t length = normalize(s).size();
        if (length < 5 || length > 15 || s.find_first_not_of("0123456789+ ()-") != string::npos ||
            s.find('+', 1) != string::npos)
            throw Error{400, "Проверьте телефон или WhatsApp"};
    }
    field(row, "company", 120);
    field(row, "note", 1000);
    field(row, "email", 200);
    field(row, "maxlink", 300);
    field(row, "telegram", 120);
    const auto tags = row.value("tags", json::array());
    if (!tags.is_array() || tags.size() > 20)
        throw Error{400, "До 20 тегов"};
    for (const auto &tag : tags) {
        auto label = field(json{{"tag", tag}}, "tag", 40);
        if (label.empty() || label.find_first_of(",\r\n") != string::npos)
            throw Error{400, "Проверьте тег"};
    }
}

// Из базы и из текущего файла учитываем оба телефона. Однофамильцев сохраняем.
json preview(const json &rows, const json &existing) {
    if (!rows.is_array() || rows.empty() || rows.size() > 500)
        throw Error{400, "От 1 до 500 записей"};
    set<string> known;
    for (auto &c : existing)
        for (auto &n : numbers(c))
            known.insert(n);
    json fresh = json::array();
    int errors = 0, dupes = 0;
    for (const auto &row : rows) {
        try {
            validate(row);
        } catch (const Error &) {
            ++errors;
            continue;
        }
        auto phones = numbers(row);
        bool duplicate = false;
        for (auto &n : phones)
            if (known.count(n))
                duplicate = true;
        if (duplicate) {
            ++dupes;
            continue;
        }
        known.insert(phones.begin(), phones.end());
        fresh.push_back(row);
    }
    return {{"fresh", fresh}, {"errors", errors}, {"dupes", dupes}};
}

json examples() {
    vector<string> names = {"Алина Власова", "Андрей Соколов", "Анна Белова",    "Виктор Орлов",
                            "Дарья Ким",     "Дмитрий Волков", "Егор Павлов",    "Илья Миронов",
                            "Кирилл Зуев",   "Мария Лебедева", "Полина Крылова", "Роман Петров",
                            "Софья Лукина",  "Тимур Данилов",  "Юлия Котова"};
    vector<string> groups = {"Университет", "Друзья", "Работа", "Семья"};
    vector<string> companies = {"НГТУ НЭТИ", "Студия «Луч»", "Бюро «Север»", ""};
    json result = json::array();
    for (size_t i = 0; i < names.size(); ++i) {
        string suffix = to_string(100 + i).substr(1);
        vector<string> tags = {groups[i % 4]};
        if (i % 4 == 0)
            tags.push_back("АБ-520");
        result.push_back({{"name", names[i]},
                          {"phone", "+7 (000) 555-01-" + suffix},
                          {"tags", tags},
                          {"company", companies[i % 4]},
                          {"favorite", i % 4 == 0},
                          {"email", "demo" + suffix + "@example.org"},
                          {"telegram", "@demo_contact_" + suffix},
                          {"whatsapp", "+700055501" + suffix}});
    }
    return result;
}
