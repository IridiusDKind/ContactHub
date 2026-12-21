#include "contacts.hpp"
#include "qrcodegen.hpp"
#include <map>
#include <sstream>
using namespace std;

namespace {
const map<string, string> headers = {
    {"name", "ФИО"},    {"phone", "Телефон"},       {"extra", "Второй телефон"},
    {"email", "Почта"}, {"telegram", "Telegram"},   {"whatsapp", "WhatsApp"},
    {"maxlink", "MAX"}, {"company", "Организация"}, {"note", "Заметки"},
    {"tags", "Теги"}};
const map<string, string> codes = {
    {"name", "FN"},        {"phone", "TEL;TYPE=CELL"}, {"extra", "TEL;TYPE=WORK"},
    {"email", "EMAIL"},    {"telegram", "X-TELEGRAM"}, {"whatsapp", "X-WHATSAPP"},
    {"maxlink", "X-MAX"},  {"company", "ORG"},         {"note", "NOTE"},
    {"tags", "CATEGORIES"}};

string trim(const string &s) {
    auto start = s.find_first_not_of(" \t\r\n");
    if (start == string::npos)
        return "";
    return s.substr(start, s.find_last_not_of(" \t\r\n") - start + 1);
}
string value(const json &row, string key) {
    if (key != "tags")
        return row.value(key, "");
    string s;
    for (string t : row.at("tags")) {
        if (!s.empty())
            s += ",";
        s += t;
    }
    return s;
}
void assignField(json &c, const string &key, string s) {
    if (key.empty())
        return;
    if (key != "tags") {
        c[key] = s;
        return;
    }
    istringstream input(s);
    c[key] = json::array();
    string tag;
    while (getline(input, tag, ','))
        if (!trim(tag).empty())
            c[key].push_back(trim(tag));
}
// Не даём табличному редактору принять текст за формулу.
bool formula(const string &s) {
    auto pos = s.find_first_not_of(" \t\r\n");
    return pos != string::npos && string("=+-@").find(s[pos]) != string::npos;
}
string quote(const string &s) {
    string out = "\"";
    if (formula(s) || (!s.empty() && s[0] == '\''))
        out += '\'';
    for (char ch : s) {
        if (ch == '"')
            out += '"';
        out += ch;
    }
    return out + '"';
}
json csv(string text) {
    string header = text.substr(0, text.find('\n'));
    char delimiter = header.find(';') == string::npos ? ',' : ';';
    vector<string> keys, cells;
    bool quoted = false;
    string cell;
    json result = json::array();
    text += '\n';
    for (size_t i = 0; i < text.size(); ++i) {
        char ch = text[i];
        if (ch == '"') {
            if (quoted && text[i + 1] == '"') {
                cell += '"';
                ++i;
            } else
                quoted = !quoted;
            continue;
        }
        if (quoted || (ch != '\n' && ch != delimiter)) {
            cell += ch;
            continue;
        }
        if (ch == '\n' && !cell.empty() && cell.back() == '\r')
            cell.pop_back();
        if (cell.size() > 1 && cell[0] == '\'' && (cell[1] == '\'' || formula(cell.substr(1))))
            cell.erase(0, 1);
        cells.push_back(cell);
        cell.clear();
        if (cells.size() > 128)
            throw Error{400, "Слишком много столбцов"};
        if (ch != '\n')
            continue;
        if (keys.empty()) {
            for (auto &title : cells) {
                string key;
                for (auto &[id, caption] : headers)
                    if (trim(title) == caption || trim(title) == id)
                        key = id;
                keys.push_back(key);
            }
            if (find(keys.begin(), keys.end(), "name") == keys.end())
                throw Error{400, "Нет столбца ФИО или name"};
        } else if (cells.size() != 1 || !cells.front().empty()) {
            json c = {{"tags", json::array()}};
            for (size_t j = 0; j < min(cells.size(), keys.size()); ++j)
                assignField(c, keys[j], cells[j]);
            result.push_back(c);
            if (result.size() > 500)
                throw Error{400, "Максимум 500 записей"};
        }
        cells.clear();
    }
    if (quoted)
        throw Error{400, "Незакрытые кавычки в CSV"};
    return result;
}
string escapeVcard(string s) {
    string out;
    for (char c : s) {
        if (c == '\r')
            continue;
        if (c == '\n') {
            out += "\\n";
            continue;
        }
        if (c == '\\' || c == ',' || c == ';')
            out += '\\';
        out += c;
    }
    return out;
}
string unescapeVcard(const string &s) {
    string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            ++i;
            out += (s[i] == 'n' || s[i] == 'N') ? '\n' : s[i];
        } else
            out += s[i];
    }
    return out;
}
// Строка vCard ограничена 75 байтами. Нельзя разрезать символ UTF-8.
string fold(const string &line) {
    string out;
    size_t i = 0;
    while (i < line.size()) {
        size_t end = min(line.size(), i + (i == 0 ? 75 : 74));
        while (end < line.size() && (line[end] & 192) == 128)
            --end;
        if (i)
            out += " ";
        out += line.substr(i, end - i) + "\r\n";
        i = end;
    }
    return out;
}
string card(const json &row, const vector<string> &keys) {
    string out = "BEGIN:VCARD\r\nVERSION:3.0\r\n";
    out += fold("N:" + escapeVcard(row.at("name")) + ";;;;");
    for (auto &k : keys) {
        auto v = value(row, k);
        if (!v.empty())
            out += fold(codes.at(k) + ":" + (k == "tags" ? v : escapeVcard(v)));
    }
    return out + "END:VCARD\r\n";
}
json vcf(const string &text) {
    istringstream file(text);
    vector<string> lines;
    string line;
    while (getline(file, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (!lines.empty() && !line.empty() && (line[0] == ' ' || line[0] == '\t'))
            lines.back() += line.substr(1);
        else if (!line.empty())
            lines.push_back(line);
    }
    json c, rows = json::array();
    for (auto &s : lines) {
        auto colon = s.find(':');
        if (colon == string::npos)
            continue;
        string key = s.substr(0, colon);
        for (char &ch : key)
            if (ch >= 'a' && ch <= 'z')
                ch -= 'a' - 'A';
        string prop = key.substr(0, key.find(';'));
        prop = prop.substr(prop.rfind('.') + 1);
        string v = unescapeVcard(s.substr(colon + 1));
        if (prop == "BEGIN" && v == "VCARD") {
            c = {{"tags", json::array()}};
            continue;
        }
        if (c.is_null())
            continue;
        if (prop == "END" && v == "VCARD") {
            rows.push_back(c);
            c = nullptr;
            if (rows.size() > 500)
                throw Error{400, "Максимум 500 записей"};
        } else if (prop == "N" && !c.contains("name")) {
            replace(v.begin(), v.end(), ';', ' ');
            c["name"] = trim(v);
        } else if (prop == "TEL") {
            if (!c.contains("phone") && key != "TEL;TYPE=WORK")
                c["phone"] = v;
            else if (!c.contains("extra"))
                c["extra"] = v;
            else if (!c.contains("phone"))
                c["phone"] = v;
        } else {
            for (auto &[id, code] : codes)
                if (code == prop)
                    assignField(c, id, v);
        }
    }
    if (!c.is_null())
        throw Error{400, "Незавершённая визитка"};
    return rows;
}
} // namespace

json readFile(const string &format, const string &text) {
    if (text.size() > 2000000)
        throw Error{400, "Файл больше 2 МБ"};
    if (format == "vcf")
        return vcf(text);
    if (format == "csv")
        return csv(text.substr(text.compare(0, 3, "\xef\xbb\xbf") == 0 ? 3 : 0));
    throw Error{400, "Поддерживаются CSV и VCF"};
}
string writeFile(const string &format, const json &rows, const vector<string> &keys) {
    if (rows.empty() || keys.empty() || keys.size() > headers.size())
        throw Error{400, "Выберите поля и контакты"};
    for (auto &k : keys)
        if (!headers.count(k))
            throw Error{400, "Неизвестное поле"};
    string result;
    if (format == "vcf") {
        if (find(keys.begin(), keys.end(), "name") == keys.end())
            throw Error{400, "Для VCF требуется ФИО"};
        for (auto &c : rows)
            result += card(c, keys);
    } else if (format == "csv") {
        result = "\xef\xbb\xbf";
        for (size_t i = 0; i < keys.size(); ++i)
            result += (i ? ";" : "") + quote(headers.at(keys[i]));
        result += "\r\n";
        for (auto &c : rows) {
            for (size_t i = 0; i < keys.size(); ++i)
                result += (i ? ";" : "") + quote(value(c, keys[i]));
            result += "\r\n";
        }
    } else
        throw Error{400, "Неизвестный формат"};
    return result;
}
string qrCode(const json &contact) {
    using qrcodegen::QrCode;
    auto text = card(contact, {"name", "phone", "extra", "email"});
    auto qr = QrCode::encodeText(text.c_str(), QrCode::Ecc::MEDIUM);
    int size = qr.getSize() + 8;
    ostringstream out;
    out << "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 " << size << " " << size
        << "' shape-rendering='crispEdges'><path fill='black' d='";
    for (int y = 0; y < qr.getSize(); ++y)
        for (int x = 0; x < qr.getSize(); ++x)
            if (qr.getModule(x, y))
                out << "M" << x + 4 << " " << y + 4 << "h1v1h-1z";
    return out.str() + "'/></svg>";
}
