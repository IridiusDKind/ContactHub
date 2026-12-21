// Проверка вывода текста в локальной тестовой базе. Требуется Playwright.
import {chromium} from "playwright";
import {randomUUID} from "node:crypto";
import assert from "node:assert/strict";
const browser=await chromium.launch();
try {
    const page=await browser.newPage();
    await page.goto("http://127.0.0.1:"+Number(process.env.CONTACTHUB_PORT||8080));
    await page.fill("[name=login]",randomUUID());
    await page.fill("[name=password]",randomUUID());
    await page.click("[value=register]");
    await page.waitForSelector("#seed");
    await page.click("#add");
    const name="О'Нил <em>Архив</em>";
    await page.fill("[name=name]",name);
    await page.fill("[name=note]","Раздел <em>отдел</em>");
    await page.click("form .blue");
    await page.locator(".hero h2").filter({hasText:"Архив"}).waitFor();
    assert.equal(await page.locator("article em,.row em").count(),0);
    assert.equal(await page.locator(".hero h2").textContent(),name);
    console.log("Текстовая разметка отображена буквально");
} finally {
    await browser.close();
}
