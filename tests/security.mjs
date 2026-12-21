// Проверки контрактов собственного локального сервера. Использовать на пустом тестовом стенде.
import assert from "node:assert/strict";
import { randomUUID } from "node:crypto";
const port = Number(process.env.CONTACTHUB_PORT || 8080);
const url = "http://127.0.0.1:" + port;
let count = 0;
function check(name, condition) {
  assert.ok(condition, name);
  console.log(++count, name, "OK");
}
async function request(op, body, token = "", type = "application/json") {
  const response = await fetch(url + "/api/" + op, {
    method: "POST",
    headers: { "Content-Type": type, "X-Session": token },
    body: JSON.stringify(body),
  });
  const result = await response.json();
  return { status: response.status, result, headers: response.headers };
}
const account = { login: randomUUID(), password: randomUUID() };
const a = (await request("register", account)).result.token;
const b = (await request("register", { ...account, login: randomUUID() })).result.token;
assert(a && b);
check("Неавторизованный запрос", (await request("list", {})).status === 401);
check("Неверный тип тела", (await request("list", {}, a, "text/plain")).status === 415);
const original = { name: "О'Брайен", company: "Бюро «Север» (отдел 1)", tags: ["L'été"], note: "Первая строка; вторая строка" };
const { id } = (await request("save", original, a)).result;
const list = () => request("list", {}, a);
const one = await list();
const row = one.result[0];
check("Апострофы и разделители сохраняются как данные", one.result.length === 1 && row.name === original.name && row.note === original.note && row.tags[0] === original.tags[0]);
check("Ответы с данными не кешируются", one.headers.get("cache-control") === "no-store");
check("Служебные поля исключены", !["owner_id","password_hash","session_hash"].some(k=>k in row));
check("Разделение списков", (await request("list", {}, b)).result.length === 0);
for (const [op,body] of Object.entries({save:{...original,id},delete:{id},qr:{ids:[id]},export:{ids:[id],keys:["name"],format:"csv"}})) {
  check("Проверка владельца при "+op,(await request(op,body,b)).status===404);
}
check("Ограничение длины", (await request("save",{name:"Я".repeat(121)},a)).status===400);
check("Проверка телефона", (await request("save",{name:"Абонент",phone:"abc"},a)).status===400);
check("Отказ при ошибке пакета", (await request("import",[{name:"Первый"},{name:""}],a)).status===400 && (await list()).result.length===1);
check("Предел размера файла", (await request("preview",{text:"a".repeat(2000001),format:"csv"},a)).status===400);
check("Предел количества записей", (await request("import",Array(501).fill({name:"Абонент"}),a)).status===400);
const exportFields = async(keys)=>request("export",{format:"csv",keys,ids:[id]},a);
check("Запрет неизвестного поля", (await exportFields(["unknown"])).status===400);
check("Минимизация экспорта", !(await exportFields(["name"])).result.text.includes(original.note));
await request("save",{...original,id,note:"=1+1"},a);
check("Значение CSV помечено как текст", (await exportFields(["note"])).result.text.includes("'=1+1"));
const html = await fetch(url);
check("Ограничение встраивания и типа содержимого", html.headers.get("content-security-policy")?.includes("frame-ancestors 'none'") && html.headers.get("x-content-type-options")==="nosniff");
const relogin=(await request("login",account)).result.token;
check("Завершение старого сеанса", relogin && (await list()).status===401);
await request("logout",{},relogin);
check("Завершение сеанса при выходе",(await request("list",{},relogin)).status===401);
