#include "contacts.hpp"
#include "rate_limit.hpp"
#include <algorithm>
#include <httplib.h>
#include <map>
#include <pqxx/pqxx>

#include <sodium.h>
using namespace std;

using Tx = pqxx::work;

string sessionHash(const string &token) {
    unsigned char hash[32];
    crypto_generichash(hash, sizeof hash, (const unsigned char *)token.data(), token.size(),
                       nullptr, 0);
    char hex[65];
    return sodium_bin2hex(hex, sizeof hex, hash, sizeof hash);
}

void logEvent(Tx &db, int user, string action) {
    db.exec_params("INSERT INTO logs(owner_id,action) VALUES($1,$2)", user, action);
}

json login(Tx &db, const json &data, bool signup) {
    string name = field(data, "login", 64), pass = field(data, "password", 128);
    auto length = [](const string &text) {
        return count_if(text.begin(), text.end(), [](unsigned char c) { return (c & 192) != 128; });
    };
    if (length(name) < 2 || name.find_first_of(" \t\n\r") != string::npos || length(pass) < 8)
        throw Error{400, "Логин от 2 символов без пробелов, пароль от 8 символов"};
    int user;
    if (signup) {
        char hash[crypto_pwhash_STRBYTES];
        if (crypto_pwhash_str(hash, pass.data(), pass.size(), crypto_pwhash_OPSLIMIT_INTERACTIVE,
                              crypto_pwhash_MEMLIMIT_INTERACTIVE) != 0)
            throw Error{503, "Недостаточно памяти"};
        auto r = db.exec_params("INSERT INTO users(login,password_hash) VALUES($1,$2) ON CONFLICT "
                                "DO NOTHING RETURNING id",
                                name, string(hash));
        if (r.empty())
            throw Error{409, "Логин занят"};
        user = r[0][0].as<int>();
    } else {
        auto r = db.exec_params("SELECT id,password_hash FROM users WHERE login=$1", name);
        if (r.empty() || crypto_pwhash_str_verify(r[0][1].c_str(), pass.data(), pass.size()) != 0)
            throw Error{401, "Неверный логин или пароль"};
        user = r[0][0].as<int>();
    }
    unsigned char bytes[32];
    randombytes_buf(bytes, sizeof bytes);
    char token[65];
    sodium_bin2hex(token, sizeof token, bytes, sizeof bytes);
    db.exec_params("UPDATE users SET session_hash=$1,expires=now()+interval '8 hours' WHERE id=$2",
                   sessionHash(token), user);
    logEvent(db, user, signup ? "Регистрация" : "Вход");
    return {{"token", string(token)}};
}

int save(Tx &db, int user, const json &row) {
    int id = row.value("id", 0);
    string name = field(row, "name", 120), phone = field(row, "phone", 40),
           extra = field(row, "extra", 40);
    validate(row);
    string sql =
        id ? R"(UPDATE contacts SET name=$2,phone=$3,extra=$4,email=$5,telegram=$6,
        whatsapp=$7,maxlink=$8,company=$9,note=$10,favorite=$11 WHERE owner_id=$1 AND id=$12 RETURNING id)"
           : R"(INSERT INTO contacts(owner_id,name,phone,extra,email,telegram,whatsapp,maxlink,company,note,favorite)
        SELECT $1::int,$2,$3,$4,$5,$6,$7,$8,$9,$10,$11::boolean WHERE $12::int=0 RETURNING id)";
    auto r = db.exec_params(sql, user, name, phone, extra, field(row, "email", 200),
                            field(row, "telegram", 120), field(row, "whatsapp", 40),
                            field(row, "maxlink", 300), field(row, "company", 120),
                            field(row, "note", 1000), row.value("favorite", false), id);
    if (r.empty())
        throw Error{404, "Нет контакта"};
    id = r[0][0].as<int>();
    db.exec_params("DELETE FROM contact_tags WHERE owner_id=$1 AND contact_id=$2", user, id);
    auto tags = row.value("tags", json::array());

    for (string label : tags) {
        if (label.empty() || label.find(char(0)) != string::npos)
            throw Error{400, "Пустой тег"};
        auto tag = db.exec_params(R"(INSERT INTO tags(owner_id,label) VALUES($1,$2)
          ON CONFLICT(owner_id,label) DO UPDATE SET label=excluded.label RETURNING id)",
                                  user, label);
        db.exec_params("INSERT INTO contact_tags VALUES($1,$2,$3) ON CONFLICT DO NOTHING", user, id,
                       tag[0][0].as<int>());
    }
    return id;
}

json contacts(Tx &db, int user) {
    json rows = json::array();
    for (auto row : db.exec_params(R"(SELECT (to_jsonb(c)-'owner_id') || jsonb_build_object('tags',
          ARRAY(SELECT t.label FROM tags t JOIN contact_tags ct ON ct.tag_id=t.id
          WHERE ct.contact_id=c.id AND t.owner_id=$1 ORDER BY t.label))
          FROM contacts c WHERE owner_id=$1 ORDER BY c.name)",
                                   user))
        rows.push_back(json::parse(row[0].c_str()));
    return rows;
}

json request(Tx &db, const httplib::Request &req) {
    string op = req.matches[1].str();
    json data = json::parse(req.body);
    if (op == "register" || op == "login")
        return login(db, data, op == "register");
    auto r =
        db.exec_params("SELECT id FROM users WHERE session_hash=$1 AND expires>now() FOR UPDATE",
                       sessionHash(req.get_header_value("X-Session")));
    if (r.empty())
        throw Error{401, "Войдите в справочник"};
    int user = r[0][0].as<int>();

    if (op == "list")
        return contacts(db, user);
    if (op == "history") {
        json events = json::array();
        for (auto event : db.exec_params("SELECT action,extract(epoch from created_at)::bigint "
                                         "FROM logs WHERE owner_id=$1 ORDER BY id DESC LIMIT 50",
                                         user))
            events.push_back({{"action", event[0].c_str()}, {"time", event[1].as<long long>()}});
        return events;
    }
    // Предварительная проверка файла ничего не записывает в базу.
    if (op == "preview")
        return preview(readFile(data.at("format"), data.at("text")), contacts(db, user));
    if (op == "export" || op == "qr") {
        auto ids = data.at("ids").get<vector<int>>();
        // Данные для выдачи берём только из справочника владельца сессии.
        map<int, json> available;
        for (auto &c : contacts(db, user))
            available.emplace(c.at("id").get<int>(), c);
        json chosen = json::array();
        for (int id : ids) {
            if (!available.count(id))
                throw Error{404, "Нет контакта"};
            chosen.push_back(available.at(id));
            available.erase(id);
        }
        if (op == "qr") {
            if (chosen.size() != 1)
                throw Error{400, "Выберите одну карточку"};
            logEvent(db, user, "Визитка QR");
            return {{"svg", qrCode(chosen.front())}};
        }
        string format = data.at("format");
        auto text = writeFile(format, chosen, data.at("keys").get<vector<string>>());
        logEvent(db, user, "Экспорт " + format + " · " + to_string(chosen.size()));
        return {{"text", text}};
    }
    if (op == "logout") {
        db.exec_params("UPDATE users SET session_hash=NULL WHERE id=$1", user);
        logEvent(db, user, "Выход");
    } else if (op == "save") {

        validate(data);
        if (!data.value("confirmed", false)) {
            auto current = numbers(data);
            for (auto &c : contacts(db, user)) {
                if (c.at("id") == data.value("id", 0))
                    continue;
                for (auto &phone : numbers(c))
                    if (find(current.begin(), current.end(), phone) != current.end())
                        return {{"duplicate", c.at("name")}};
            }
        }
        int id = save(db, user, data);
        logEvent(db, user, data.value("id", 0) ? "Изменение" : "Создание");
        return {{"id", id}};
    } else if (op == "import" || op == "seed") {
        auto existing = contacts(db, user);
        if (op == "seed") {
            if (!existing.empty())
                throw Error{409, "Справочник уже заполнен"};
            data = examples();
        }
        auto check = preview(data, existing);
        if (check.at("errors") != 0)
            throw Error{400, "Проверьте записи. Импорт отменён"};
        for (auto &c : check["fresh"]) {
            c["id"] = 0;
            save(db, user, c);
        }
        logEvent(db, user, "Импорт · " + to_string(check["fresh"].size()));
        return {{"added", check["fresh"].size()}, {"skipped", check["dupes"]}};
    } else if (op == "delete") {
        if (!db.exec_params("DELETE FROM contacts WHERE owner_id=$1 AND id=$2", user,
                            data.at("id").get<int>())
                 .affected_rows())
            throw Error{404, "Нет контакта"};
        logEvent(db, user, "Удаление");
    } else
        throw Error{404, "Нет операции"};
    return json::object();
}

int main() {
    if (sodium_init() < 0)
        return 1;
    httplib::Server server;
    server.set_payload_max_length(12 * 1024 * 1024);
    if (!server.set_mount_point("/", "./web"))
        return 2;
    server.set_default_headers({{"X-Content-Type-Options", "nosniff"},
                                {"Content-Security-Policy",
                                 "default-src 'self'; style-src 'self' 'unsafe-inline'; "
                                 "frame-ancestors 'none'; base-uri 'none'; form-action 'self'"}});
    server.Get("/health", [](const httplib::Request &, httplib::Response &res) {
        try {
            pqxx::connection db{};
            pqxx::read_transaction tx(db);
            tx.exec("SELECT id FROM contacts LIMIT 0");
            res.set_content("ok", "text/plain");
        } catch (const exception &) {
            res.status = 503;
        }
    });
    AuthLimit authLimit;
    server.Post("/api/([a-z]+)", [&authLimit](const httplib::Request &req, httplib::Response &res) {
        json result;
        try {
            if (req.get_header_value("Content-Type") != "application/json")
                throw Error{415, "Нужен JSON"};
            const auto operation = req.matches[1].str();
            if ((operation == "login" || operation == "register") && !authLimit.allow())
                throw Error{429, "Слишком много попыток. Повторите вход через минуту"};
            pqxx::connection connection{};
            // Один запрос — одна транзакция. При исключении изменения отменяются.
            Tx db(connection);
            result = request(db, req);
            db.commit();
        } catch (const Error &e) {
            res.status = e.code;
            result = {{"error", e.message}};
        } catch (const json::exception &) {
            res.status = 400;
            result = {{"error", "Ошибка формата"}};
        } catch (const pqxx::data_exception &) {
            res.status = 400;
            result = {{"error", "Проверьте длину полей"}};
        } catch (const exception &) {
            res.status = 500;
            result = {{"error", "Ошибка сервера или базы данных"}};
        }
        res.set_header("Cache-Control", "no-store");
        res.set_content(result.dump(), "application/json");
    });
    int port = getenv("CONTACTHUB_PORT") ? stoi(getenv("CONTACTHUB_PORT")) : 8080;
    return server.listen(getenv("IN_CONTAINER") ? "0.0.0.0" : "127.0.0.1", port) ? 0 : 3;
}
