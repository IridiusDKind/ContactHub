const fields = {
  name: "ФИО",
  phone: "Телефон",
  extra: "Второй телефон",
  email: "Почта",
  telegram: "Telegram",
  whatsapp: "WhatsApp",
  maxlink: "MAX",
  company: "Организация",
  note: "Заметки",
  tags: "Теги",
};
function digits(s = "") {
  return s.replace(/\D/g, "").replace(/^8(?=\d{10}$)/, "7");
}
function numbers(c) {
  return [digits(c.phone), digits(c.extra)].filter(Boolean);
}
function splitTags(s) {
  return [
    ...new Set(
      s
        .split(",")
        .map((t) => t.trim())
        .filter(Boolean),
    ),
  ];
}
const $ = (id) => document.getElementById(id);
const esc = (s) =>
  String(s ?? "")
    .replaceAll("&", "&amp;")
    .replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;")
    .replaceAll('"', "&quot;");
const paths = {
  book: "M5 3h15v18H5z M3 7h4M3 12h4M3 17h4M11 15q2-4 6 0 M14 8a2 2 0 1 0 .01 0",
  in: "M12 3v12m-5-5 5 5 5-5M4 16v5h16v-5",
  out: "M12 15V3m-5 5 5-5 5 5M4 16v5h16v-5",
  plus: "M12 4v16M4 12h16",
  search: "M10 3a7 7 0 1 0 .01 0M15 15l6 6",
  copy: "M8 8h12v13H8z M4 16V3h12",
  star: "M12 2l3 6.5 7 1-5 5 1 7-6-3.5-6 3.5 1-7-5-5 7-1z",
  users: "M9 4a4 4 0 1 0 .01 0M2 21q0-6 7-6t7 6M16 5q6 3 0 6M18 15q4 1 4 6",
  phone: "M4 3h5l1 5-3 2q2 5 7 7l2-3 5 1v5Q6 23 3 5z",
  email: "M3 5h18v14H3z M3 6l9 7 9-7",
  chat: "M3 4h18v13H9l-6 4z M8 10h8",
  edit: "M4 16L17 3l4 4L8 20l-5 1z M14 6l4 4",
  qr: "M3 3h6v6H3zM15 3h6v6h-6zM3 15h6v6H3zM15 15v6h3M21 21v-6h-2",
  close: "M6 6l12 12M6 18L18 6",
  note: "M5 3h14v18H5zM9 9h6M9 14h5",
};
function icon(k, fill = false) {
  return `<svg aria-hidden="true" viewBox="0 0 24 24" fill="${fill ? "currentColor" : "none"}" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="${paths[k]}"/></svg>`;
}
document
  .querySelectorAll("[data-icon]")
  .forEach((e) => (e.innerHTML = icon(e.dataset.icon)));
let rows = [],
  visible = [],
  selected = new Set(),
  current,
  filter = "",
  reverse = false;
const modal = $("modal");
let timer;
function notice(s) {
  const el = $("toast");
  (modal.open ? modal : document.body).append(el);
  el.hidden = false;
  el.textContent = s;
  clearTimeout(timer);
  timer = setTimeout(() => {
    el.hidden = true;
    document.body.append(el);
  }, 3300);
}
function popup(title, body, ok, action, lock = false) {
  document.body.append($("toast"));
  modal.innerHTML = `<form><div class="flex between"><h2>${esc(title)}</h2>${lock ? "" : `<button type="button" class="plain" id="close" aria-label="Закрыть">${icon("close")}</button>`}</div>${body}${ok ? `<button class="blue">${ok}</button>` : ""}</form>`;
  if (!lock) $("close").onclick = () => modal.close();
  modal.oncancel = (e) => {
    if (lock) e.preventDefault();
  };
  modal.querySelector("form").onsubmit = async (e) => {
    e.preventDefault();
    const b = e.submitter;
    if (b) b.disabled = true;
    try {
      if (action) await action(new FormData(e.target), b);
    } catch (err) {
      notice(err.message);
    } finally {
      if (b) b.disabled = false;
    }
  };
  if (!modal.open) modal.showModal();
}
async function api(op, data = {}) {
  const res = await fetch("/api/" + op, {
    method: "POST",
    headers: {
      "Content-Type": "application/json",
      "X-Session": sessionStorage.token || "",
    },
    body: JSON.stringify(data),
  });
  const out = await res.json();
  if (!res.ok) {
    if (res.status === 401 && op !== "login") {
      sessionStorage.removeItem("token");
      sessionStorage.removeItem("user");
      location.reload();
    }
    throw Error(out.error);
  }
  return out;
}
function auth() {
  popup(
    "Мой справочник",
    `<p class="muted">Войдите или создайте локальную учётную запись</p><div class="grid"><label class="wide">Логин<input name="login" autocomplete="username" required minlength="2" maxlength="64"></label><label class="wide">Пароль<input name="password" type="password" placeholder="От 8 символов" required minlength="8" maxlength="128" autocomplete="current-password"></label></div><div class="flex"><button value="login" class="blue">Войти</button><button value="register">Регистрация</button></div>`,
    "",
    async (f, b) => {
      const data = Object.fromEntries(f);
      sessionStorage.token = (await api(b.value, data)).token;
      sessionStorage.user = data.login;
      modal.close();
      await load();
    },
    true,
  );
}
async function load() {
  rows = await api("list");
  $("account").innerHTML =
    esc(sessionStorage.user) +
    '<button id="history">Журнал действий</button><button id="logout">Выйти</button>';
  $("history").onclick = async () => {
    const events = await api("history");
    popup(
      "Последние действия",
      events
        .map(
          (event) =>
            '<div class="info between"><span>' +
            esc(event.action) +
            "</span><small>" +
            new Date(event.time * 1000).toLocaleString("ru-RU") +
            "</small></div>",
        )
        .join(""),
    );
  };
  $("logout").onclick = async () => {
    await api("logout");
    sessionStorage.removeItem("token");
    sessionStorage.removeItem("user");
    location.reload();
  };
  render();
}
function hue(s) {
  return [221, 160, 29, 270, 344, 195][
    Array.from(s).reduce((n, c) => n + c.charCodeAt(0), 0) % 6
  ];
}
function avatar(c) {
  return `<div class="avatar" style="--h:${hue(c.name)}">${esc(
    c.name
      .trim()
      .split(/\s+/)
      .slice(0, 2)
      .map((s) => s[0])
      .join("")
      .toUpperCase(),
  )}</div>`;
}
function render() {
  const tags = [...new Set(rows.flatMap((c) => c.tags))].sort((a, b) =>
    a.localeCompare(b, "ru"),
  );
  const links = ["", "*", ...tags.map((t) => "#" + t)];
  if (!links.includes(filter)) filter = "";
  const matches = (c, k) =>
    !k || (k === "*" ? c.favorite : c.tags.includes(k.slice(1)));
  const label = (k) =>
    !k ? "Все контакты" : k === "*" ? "Избранное" : k.slice(1);
  $("nav").innerHTML =
    "<h4>Справочник</h4>" +
    links
      .map(
        (k, i) =>
          `${i === 2 ? "<h4>Теги</h4>" : ""}<button class="${filter === k ? "active" : ""}">${i < 2 ? icon(i ? "star" : "users") : `<span class="dot" style="--h:${hue(label(k))}"></span>`}${esc(label(k))}<span>${rows.filter((c) => matches(c, k)).length}</span></button>`,
      )
      .join("");
  $("nav")
    .querySelectorAll("button")
    .forEach(
      (b, i) =>
        (b.onclick = () => {
          filter = links[i];
          $("query").value = "";
          reset();
        }),
    );
  const q = $("query").value.toLowerCase().trim();
  visible = rows.filter(
    (c) =>
      matches(c, filter) &&
      (!q ||
        Object.keys(fields).some((k) =>
          String(c[k] || "")
            .toLowerCase()
            .includes(q),
        ) ||
        (/^[+()\d -]+$/.test(q) &&
          digits(q) &&
          numbers(c).some((n) => n.includes(digits(q))))),
  );
  visible.sort(
    (a, b) => a.name.localeCompare(b.name, "ru") * (reverse ? -1 : 1),
  );
  selected = new Set(
    [...selected].filter((id) => visible.some((c) => c.id === id)),
  );
  if (!visible.length) document.body.classList.remove("detail");
  $("heading").innerHTML =
    esc(label(filter)) + ` <small>${visible.length}</small>`;
  if (!visible.some((c) => c.id === current)) current = visible[0]?.id;
  $("list").innerHTML =
    visible
      .map(
        (c) =>
          `<div tabindex="0" class="row ${current === c.id ? "active" : ""}"><input type="checkbox" aria-label="Выбрать ${esc(c.name)}" ${selected.has(c.id) ? "checked" : ""}>${avatar(c)}<div class="grow"><b>${esc(c.name)}</b><small>${esc(c.phone || c.email || "Без номера")}</small></div>${c.favorite ? '<span class="gold">' + icon("star", true) + "</span>" : ""}</div>`,
      )
      .join("") || '<p class="empty">Контактов нет</p>';
  $("list")
    .querySelectorAll(".row")
    .forEach((e, i) => {
      const id = visible[i].id;
      e.onclick = (ev) => {
        if (ev.target.tagName === "INPUT") {
          ev.target.checked ? selected.add(id) : selected.delete(id);
          selection();
          return;
        }
        current = id;
        document.body.classList.add("detail");
        render();
      };
      e.onkeydown = (ev) => {
        if (ev.key === "Enter") e.click();
      };
    });
  selection();
  card(visible.find((c) => c.id === current));
}
function reset() {
  current = null;
  selected.clear();
  $("list").scrollTop = 0;
  render();
}
function selection() {
  $("all").checked = !!visible.length && selected.size === visible.length;
  $("all").indeterminate = selected.size > 0 && !$("all").checked;
  $("exp").innerHTML =
    icon("out") + "Экспорт" + (selected.size ? " (" + selected.size + ")" : "");
}
function link(k, s) {
  if (k === "telegram" && /^https:\/\/t\.me\/[\w]+$/i.test(s)) return s;
  if (k === "telegram" && /^@?[\w]+$/.test(s))
    return "https://t.me/" + s.replace("@", "");
  if (k === "whatsapp" && digits(s)) return "https://wa.me/" + digits(s);
  if (k === "maxlink" && /^https:\/\/max\.ru\/\S+$/i.test(s)) return s;
  if (k === "email") return "mailto:" + encodeURIComponent(s);
  if (k === "phone" || k === "extra") return "tel:" + s.replace(/[^\d+]/g, "");
}
function card(c) {
  const panel = $("card");
  if (!c) {
    panel.innerHTML =
      '<div class="empty">Добавьте контакт или измените поиск.</div>' +
      (!rows.length
        ? '<button id="seed" class="blue">Загрузить 15 примеров</button>'
        : "");
    if ($("seed")) $("seed").onclick = () => importRows(null);
    return;
  }
  const keys = [
    "phone",
    "extra",
    "email",
    "telegram",
    "whatsapp",
    "maxlink",
    "note",
  ].filter((k) => c[k]);
  panel.innerHTML = `<div class="flex between"><button class="back">← Назад</button><button class="plain ${c.favorite ? "gold" : ""}" id="fav" title="Избранное">${icon("star", c.favorite)}</button><button id="edit">${icon("edit")}Изменить</button></div>
 <div class="hero">${avatar(c)}<h2>${esc(c.name)}</h2><p>${esc(c.company)}</p>${c.tags.map((t) => `<span class="pill" style="--h:${hue(t)}">${esc(t)}</span>`).join("")}</div>
 ${keys
   .map((k) => {
     const url = link(k, c[k]);
     return `<div class="info"><i>${icon(k === "extra" ? "phone" : paths[k] ? k : "chat")}</i><div class="grow"><small>${fields[k]}</small>${url ? `<a href="${esc(url)}" target="_blank" rel="noreferrer">${esc(c[k])}</a>` : esc(c[k])}</div><button title="Скопировать" data-copy="${k}">${icon("copy")}</button></div>`;
   })
   .join("")}
 <div class="actions flex between"><button id="share">${icon("qr")}QR-код</button><button id="remove" class="danger plain">Удалить</button></div>`;
  panel.querySelector(".back").onclick = () =>
    document.body.classList.remove("detail");
  panel.querySelectorAll("[data-copy]").forEach(
    (b) =>
      (b.onclick = async () => {
        const text = c[b.dataset.copy];
        try {
          await navigator.clipboard.writeText(text);
          notice("Скопировано");
        } catch {
          prompt("Скопируйте текст", text);
        }
      }),
  );
  $("edit").onclick = () => edit(c);
  $("fav").onclick = () => save({ ...c, favorite: !c.favorite });
  $("remove").onclick = () =>
    popup(
      "Удалить контакт?",
      `<p>${esc(c.name)} · Отменить удаление нельзя.</p>`,
      "Удалить",
      async () => {
        await api("delete", { id: c.id });
        selected.delete(c.id);
        modal.close();
        document.body.classList.remove("detail");
        await load();
      },
    );
  $("share").onclick = async () => {
    const qr = await api("qr", { ids: [c.id] });
    popup(
      "Визитка",
      `<div id="qr">${qr.svg}</div><p>${esc(c.name)} · Только имя, телефоны и почта</p>`,
    );
  };
}
async function save(c) {
  let result = await api("save", c);
  if (result.duplicate) {
    if (
      !confirm(
        "Этот номер уже есть у " + result.duplicate + ". Всё равно сохранить?",
      )
    )
      return false;
    result = await api("save", { ...c, confirmed: true });
  }
  c.id = result.id;
  current = c.id;
  modal.close();
  await load();
  return true;
}
function edit(c = { tags: filter.startsWith("#") ? [filter.slice(1)] : [] }) {
  popup(
    c.id ? "Изменить контакт" : "Новый контакт",
    '<div class="grid">' +
      Object.keys(fields)
        .map(
          (k) =>
            `<label class="${["name", "tags", "note"].includes(k) ? "wide" : ""}">${fields[k]}${k === "tags" ? " через запятую" : ""}${k === "note" ? `<textarea name="note" maxlength="1000">${esc(c.note)}</textarea>` : `<input name="${k}" value="${esc(c[k])}" maxlength="${{ phone: 40, extra: 40, whatsapp: 40, email: 200, maxlink: 300, tags: 820 }[k] || 120}" ${k === "name" ? "required" : k === "email" ? 'type="email"' : k === "maxlink" ? 'placeholder="https://max.ru/…"' : ""}>`}</label>`,
        )
        .join("") +
      "</div>",
    "Сохранить",
    async (f) => {
      const data = {
        ...c,
        ...Object.fromEntries([...f].map(([k, v]) => [k, v.trim()])),
      };
      data.tags = splitTags(data.tags);
      if (!c.id) {
        filter = "";
        $("query").value = "";
        selected.clear();
      }
      if (await save(data)) notice("Контакт сохранён");
    },
  );
}
function exporter() {
  if (!rows.length) return notice("Сначала добавьте контакты");
  popup(
    "Экспорт контактов",
    `<div class="grid"><select class="wide" name="scope">
 ${selected.size ? `<option value="selected">Выбранные (${selected.size})</option>` : ""}
 <option value="visible">Текущий список (${visible.length})</option><option value="all">Все контакты (${rows.length})</option></select>
 <select name="format" class="wide"><option value="vcf">VCF · Для телефона</option><option value="csv">CSV · Для таблицы</option></select>
 ${Object.keys(fields)
   .map(
     (k) =>
       `<label class="check"><input type="checkbox" name="key" value="${k}" ${["name", "phone", "extra", "email"].includes(k) ? "checked" : ""}>${fields[k]}</label>`,
   )
   .join("")}</div>
 <small>Для VCF требуется ФИО. Некоторые телефоны пропускают поля мессенджеров.</small>`,
    "Скачать",
    async (f) => {
      const data =
        f.get("scope") === "selected"
          ? rows.filter((c) => selected.has(c.id))
          : f.get("scope") === "visible"
            ? visible
            : rows;
      const keys = f.getAll("key"),
        format = f.get("format");
      if (!data.length || !keys.length) throw Error("Выберите контакты и поля");
      if (format === "vcf" && !keys.includes("name"))
        throw Error("Добавьте ФИО для VCF");
      const { text: content } = await api("export", {
        format,
        keys,
        ids: data.map((c) => c.id),
      });
      const a = document.createElement("a");
      a.href = URL.createObjectURL(
        new Blob([content], {
          type:
            format === "csv"
              ? "text/csv;charset=utf-8"
              : "text/vcard;charset=utf-8",
        }),
      );
      a.download = "contacts." + format;
      a.click();
      setTimeout(() => URL.revokeObjectURL(a.href), 3000);
      modal.close();
    },
  );
}
async function importRows(data) {
  const result = data ? await api("import", data) : await api("seed");
  filter = "";
  $("query").value = "";
  selected.clear();
  modal.close();
  await load();
  notice("Добавлено: " + result.added);
}
function importer() {
  popup(
    "Импорт контактов",
    '<p>CSV или VCF в UTF-8 · до 2 МБ и 500 контактов</p><div class="grid"><button id="choose" type="button" class="blue wide">Выбрать файл</button><input hidden type="file" id="file" accept=".csv,.vcf"></div><small>Для CSV нужны заголовки как в экспорте и столбец ФИО. Повторные номера и некорректные записи пропускаются.</small>',
  );
  $("choose").onclick = () => $("file").click();
  $("file").onchange = async (e) => {
    const file = e.target.files[0];
    if (!file) return;
    e.target.value = "";
    try {
      if (file.size > 2e6) throw Error("Файл больше 2 МБ");
      const text = new TextDecoder("utf-8", { fatal: true }).decode(await file.arrayBuffer());
      const format = file.name.toLowerCase().endsWith(".vcf") ? "vcf" : "csv";
      const { fresh, dupes, errors } = await api("preview", { text, format });
      popup(
        "Проверка импорта",
        `<p>Новых: ${fresh.length} · Повторов: ${dupes} · Ошибок: ${errors}</p><div style="max-height:45vh;overflow:auto">${fresh.map((c) => `<div class="info">${esc(c.name)} · ${esc(c.phone)}</div>`).join("")}</div>`,
        fresh.length ? "Добавить контакты" : "",
        () => importRows(fresh),
      );
    } catch (err) {
      notice(err instanceof TypeError ? "Проверьте кодировку файла и подключение к серверу" : err.message);
    }
  };
}
$("all").onchange = (e) => {
  selected = new Set(e.target.checked ? visible.map((c) => c.id) : []);
  render();
};
$("order").onclick = () => {
  reverse = !reverse;
  $("order").textContent = reverse ? "Я → А" : "А → Я";
  render();
};
$("query").oninput = reset;
$("imp").onclick = importer;
$("exp").onclick = exporter;
$("add").onclick = () => edit();
window.onunhandledrejection = (e) => notice(e.reason.message);
if (location.protocol === "file:")
  popup(
    "Запустите сервер",
    "<p>Откройте start.command в папке ContactHub. После запуска Docker перейдите на http://127.0.0.1:8080.</p>",
    "",
    null,
    true,
  );
else if (sessionStorage.token) load();
else auth();
