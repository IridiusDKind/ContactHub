#include "../src/contacts.hpp"
#include <iostream>
using namespace std;
int main() {
    json c = {{"name", "Пётр \"Тест\""},
              {"phone", "+7 (000) 111-22-33"},
              {"extra", "123456"},
              {"email", "a@example.org"},
              {"telegram", "@abc"},
              {"whatsapp", "123456"},
              {"maxlink", "https://max.ru/example"},
              {"company", "А;Б"},
              {"note", "=Пример,\n" + string(90, 'X') + ";Москва"},
              {"tags", {"Дом", "Учёба"}}};
    auto rows = json::array({c});
    for (string format : {"csv", "vcf"}) {
        auto text = writeFile(format, rows,
                              {"name", "phone", "extra", "email", "telegram", "whatsapp", "maxlink",
                               "company", "note", "tags"});
        if (readFile(format, text) != rows)
            return 1;
        if (writeFile(format, rows, {"name", "phone"}).find("Пример") != string::npos)
            return 2;
    }
    c["phone"] = "80001112233";
    c.erase("extra");
    if (preview(json::array({c}), rows).at("dupes") != 1)
        return 3;
    if (qrCode(c).find("<svg") != 0)
        return 4;
    cout << "CSV, VCF, duplicates, QR OK\n";
}
