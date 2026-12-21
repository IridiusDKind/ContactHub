import assert from "node:assert/strict";
import { randomUUID } from "node:crypto";
async function api(op, data = {}, token = "", code = 200) {
  const response = await fetch(
    (process.env.CONTACTHUB_URL || "http://127.0.0.1:8080") + "/api/" + op,
    {
      method: "POST",
      headers: { "Content-Type": "application/json", "X-Session": token },
      body: JSON.stringify(data),
    },
  );
  const row = await response.json();
  assert.equal(response.status, code, JSON.stringify(row));
  return row;
}
const account = { login: randomUUID(), password: randomUUID() };
await api("register", account);
const a = (await api("login", account)).token;
const b = (await api("register", { ...account, login: randomUUID() })).token;
const contact = {
  name: "Иван О'Нил",
  phone: "+7 (000) 123-45-67",
  tags: ["Учёба", "Дом"],
};
const { id } = await api("save", contact, a);
assert.equal((await api("list", {}, a))[0].tags.length, 2);
assert.deepEqual(await api("list", {}, b), []);
await api("save", { ...contact, id }, b, 404);
await api("delete", { id }, b, 404);
await api("import", [contact, { name: "" }], a, 400);
assert.equal((await api("list", {}, a)).length, 1);
await api("save", { ...contact, id, name: "Новое имя" }, a);
assert.equal((await api("list", {}, a))[0].name, "Новое имя");
await api("delete", { id }, a);
await api("logout", {}, a);
await api("list", {}, a, 401);
console.log("API OK");
const token = (await api("register", { ...account, login: randomUUID() }))
  .token;
assert.equal((await api("seed", {}, token)).added, 15);
const people = await api("list", {}, token);
const ids = [people[0].id, people[1].id];
const keys = ["name", "phone", "tags"];
await api("qr", { ids: [ids[0]] }, b, 404);
await api("export", { ids, keys, format: "csv" }, b, 404);
assert((await api("qr", { ids: [ids[0]] }, token)).svg.startsWith("<svg"));
for (const format of ["csv", "vcf"]) {
  const { text } = await api("export", { format, keys, ids }, token);
  assert(!text.includes("@example.org"));
  const preview = await api("preview", { format, text }, token);
  assert.equal(preview.dupes, 2);
  const other = (await api("preview", { format, text }, b)).fresh;
  assert.equal(other.length, 2);
  assert.equal(other[0].name, people[0].name);
}
assert.equal((await api("import", people, token)).skipped, 15);
const dup = await api(
  "save",
  { name: "Тест", phone: people[0].phone.replace("+7", "8") },
  token,
);
assert.equal(dup.duplicate, people[0].name);
assert(
  (await api("history", {}, token)).some((item) =>
    item.action.includes("Экспорт"),
  ),
);
console.log("QR, selective export, import, history OK");
