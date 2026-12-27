// JSDOM smoke test for the cleanup-only index.html page.
import { JSDOM, VirtualConsole } from "jsdom";
import { spawn } from "node:child_process";
import { readFileSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const HERE = dirname(fileURLToPath(import.meta.url));
const ROOT = dirname(HERE);
const PORT = Number(process.env.PORT || 18799);
const BASE = `http://127.0.0.1:${PORT}`;
const failures = [];
const wait = (ms) => new Promise(resolve => setTimeout(resolve, ms));
const check = (name, value, detail = "") => {
  if (value) console.log(`  ok  ${name}`);
  else { failures.push(`${name}${detail ? `: ${detail}` : ""}`); console.log(`  FAIL ${name} ${detail}`); }
};
async function waitFor(fn, name, timeout = 15000) {
  const started = Date.now();
  while (Date.now() - started < timeout) {
    try { const result = await fn(); if (result) return result; } catch (_) {}
    await wait(50);
  }
  throw new Error(`timeout: ${name}`);
}
async function createFakeAccount(nick) {
  const response = await fetch(`${BASE}/v1/accounts:signUp?key=cb4-test-key`, {
    method: "POST", headers: { "Content-Type": "application/json" },
    body: JSON.stringify({email: `${nick.toLowerCase()}@cb4.game`, password: "admin|cb4v1", returnSecureToken: true})
  });
  if (!response.ok) throw new Error(`cannot create ${nick}: ${response.status}`);
}

const server = spawn("python3", [join(HERE, "fake_firebase.py"), String(PORT)], {
  env: { ...process.env, FAKE_FB_QUIET: "1" }, stdio: ["ignore", "ignore", "pipe"]
});
let serverErrors = "";
server.stderr.on("data", data => { serverErrors += data; });
let dom;
try {
  await waitFor(async () => (await fetch(`${BASE}/__stats.json`)).ok, "fake Firebase");
  await Promise.all([createFakeAccount("qwertyuiopaj1234"), createFakeAccount("Sanch")]);
  const errors = [];
  const console = new VirtualConsole();
  console.on("jsdomError", error => errors.push(error.message));
  dom = new JSDOM(readFileSync(join(ROOT, "index.html"), "utf8"), {
    url: `${BASE}/`, runScripts: "dangerously", pretendToBeVisual: true, virtualConsole: console,
    beforeParse(window) {
      window.fetch = (...args) => fetch(...args);
      window.confirm = () => true;
      window.alert = () => {};
    }
  });
  const { window } = dom;
  const $ = selector => window.document.querySelector(selector);
  const click = selector => $(selector).dispatchEvent(new window.MouseEvent("click", { bubbles: true }));

  await wait(100);
  check("страница загрузилась без JS ошибок", errors.length === 0, errors.join(" | "));
  check("нет операционных элементов", !window.document.querySelector("[data-ev], #setBanner, #ban, #restore"));
  click("#testMode");
  $("#nick").value = "Dimasi4ek229";
  $("#password").value = "admin";
  click("#login");
  await waitFor(() => !$("#cleaner").classList.contains("hide"), "owner cleanup login");
  check("показан только интерфейс очистки", $("#clean").disabled === true && !$("#findings").textContent.includes("Сначала"));
  check("сканирование нашло корневой мусор", $("#findings").textContent.includes("freeCupsHack"));
  click("#selectRecommended");
  check("выбор мусора активирует удаление", !$("#clean").disabled);
  click("#clean");
  await waitFor(() => !$("#findings").textContent.includes("freeCupsHack") && $("#cleanNotice").textContent.includes("Сканирование завершено"), "cleanup rescan");
  check("корневой мусор удалён", !$("#findings").textContent.includes("freeCupsHack"));
  click("#logout");
  for (const nick of ["qwertyuiopaj1234", "Sanch"]) {
    $("#nick").value = nick;
    $("#password").value = "admin";
    click("#login");
    await waitFor(() => $("#authNotice").textContent.includes("только у владельца"), `${nick} cleanup refusal`);
    check(`${nick} не получает веб-очистку`, $("#cleaner").classList.contains("hide"));
  }
  check("очистка не породила JS ошибок", errors.length === 0, errors.join(" | "));
} catch (error) {
  failures.push(error.stack || String(error));
} finally {
  dom?.window.close();
  server.kill("SIGTERM");
}
if (failures.length) {
  console.error(`\nCleanup page DOM test: ${failures.length} failure(s)`);
  for (const failure of failures) console.error(`- ${failure}`);
  process.exitCode = 1;
} else {
  console.log("\nCleanup page DOM test: OK");
}
if (serverErrors) process.stderr.write(serverErrors);
