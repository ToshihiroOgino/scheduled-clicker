const RELOAD_INTERVAL_MS = 15000;
// IR operations are queued on the device, so the result shows up in the list a
// little later than the response.
const IR_SETTLE_MS = 1500;
const IR_RECORD_SETTLE_MS = 6000;

const $ = (id) => document.getElementById(id);
const statusEl = $("status");
const signalListEl = $("signal-list");
const signalNamesEl = $("signal-names");
const taskListEl = $("task-list");
const reloadEl = $("reload");

// The device handles one HTTP request at a time comfortably, so requests are
// queued instead of being fired in parallel.
let queue = Promise.resolve();
function post(path, body) {
  const send = async () => {
    const res = await fetch(path, { method: "POST", body: JSON.stringify(body) });
    if (!res.ok) {
      throw new Error(`HTTP ${res.status}`);
    }
    return res.json();
  };
  queue = queue.then(send, send);
  return queue;
}

let statusTimer;
function setStatus(text, isError) {
  statusEl.textContent = (isError ? "⚠ " : "✓ ") + text;
  statusEl.hidden = false;
  clearTimeout(statusTimer);
  statusTimer = setTimeout(() => (statusEl.hidden = true), 8000);
}

async function call(button, label, path, body) {
  button.setAttribute("aria-busy", "true");
  try {
    const json = await post(path, body);
    const failed = json.status === "error";
    setStatus(`${label}: ${json.message ?? json.status}`, failed);
    return !failed;
  } catch (e) {
    setStatus(`${label}: 通信に失敗しました (${e.message})`, true);
    return false;
  } finally {
    button.removeAttribute("aria-busy");
  }
}

// send/record/delete only queue the operation, so the response says nothing
// about whether it worked. Ask the device once it has had time to run it.
async function reportIrResult(label) {
  try {
    const json = await post("/api/ir/status", {});
    setStatus(`${label}: ${json.message ?? json.status}`, json.status === "error");
  } catch (e) {
    setStatus(`${label}: 実行結果の取得に失敗しました (${e.message})`, true);
  }
}

function emptyRow(columns, text) {
  const cell = document.createElement("td");
  cell.colSpan = columns;
  const note = document.createElement("small");
  note.textContent = text;
  cell.append(note);
  const row = document.createElement("tr");
  row.append(cell);
  return row;
}

function actionButton(label, variant, onClick) {
  const button = document.createElement("button");
  button.type = "button";
  button.className = variant;
  button.textContent = label;
  button.addEventListener("click", () => onClick(button));
  return button;
}

function renderSignals(names) {
  signalListEl.textContent = "";
  signalNamesEl.textContent = "";
  if (names.length === 0) {
    signalListEl.append(emptyRow(2, "記録された信号はありません"));
    return;
  }
  for (const name of names) {
    const option = document.createElement("option");
    option.value = name;
    signalNamesEl.append(option);

    const nameCell = document.createElement("td");
    nameCell.textContent = name;

    const group = document.createElement("div");
    group.setAttribute("role", "group");
    group.append(
      actionButton("送信", "secondary", async (button) => {
        if (await call(button, "信号送信", "/api/ir/send", { name })) {
          setTimeout(() => reportIrResult("信号送信"), IR_SETTLE_MS);
        }
      }),
      actionButton("削除", "outline secondary", async (button) => {
        if (!confirm(`信号 "${name}" を削除しますか?`)) {
          return;
        }
        if (await call(button, "信号削除", "/api/ir/delete", { name })) {
          setTimeout(() => {
            reportIrResult("信号削除");
            reloadSignals();
          }, IR_SETTLE_MS);
        }
      }),
    );
    const actionCell = document.createElement("td");
    actionCell.append(group);

    const row = document.createElement("tr");
    row.append(nameCell, actionCell);
    signalListEl.append(row);
  }
}

function renderTasks(tasks) {
  taskListEl.textContent = "";
  if (tasks.length === 0) {
    taskListEl.append(emptyRow(4, "登録されたタスクはありません"));
    return;
  }
  for (const task of tasks) {
    const row = document.createElement("tr");
    for (const value of [task.name, task.cron, task.signal_name]) {
      const cell = document.createElement("td");
      cell.textContent = value;
      row.append(cell);
    }
    const cell = document.createElement("td");
    cell.append(
      actionButton("削除", "outline secondary", async (button) => {
        if (!confirm(`タスク "${task.name}" を削除しますか?`)) {
          return;
        }
        if (await call(button, "タスク削除", "/api/task/delete", { name: task.name })) {
          reloadTasks();
        }
      }),
    );
    row.append(cell);
    taskListEl.append(row);
  }
}

async function reload(path, label, render) {
  reloadEl.setAttribute("aria-busy", "true");
  try {
    render(await post(path, {}));
  } catch (e) {
    setStatus(`${label}の取得に失敗しました (${e.message})`, true);
  } finally {
    reloadEl.removeAttribute("aria-busy");
  }
}

const reloadSignals = () =>
  reload("/api/ir/list", "信号一覧", (json) => renderSignals(json.signals ?? []));
const reloadTasks = () =>
  reload("/api/task/list", "タスク一覧", (json) => renderTasks(json.tasks ?? []));

function reloadAll() {
  reloadSignals();
  reloadTasks();
}

$("signal-form").addEventListener("submit", async (event) => {
  event.preventDefault();
  const name = $("signal-name").value.trim();
  if (name === "") {
    return;
  }
  const button = event.submitter ?? event.target.querySelector("button[type=submit]");
  setStatus("記録待機中: リモコンを受信機に向けてボタンを押してください", false);
  if (await call(button, "信号記録", "/api/ir/record", { name })) {
    $("signal-name").value = "";
    setTimeout(() => {
      reportIrResult("信号記録");
      reloadSignals();
    }, IR_RECORD_SETTLE_MS);
  }
});

$("task-form").addEventListener("submit", async (event) => {
  event.preventDefault();
  const body = {
    name: $("task-name").value.trim(),
    cron: $("task-cron").value.trim(),
    signal_name: $("task-signal").value.trim(),
  };
  const button = event.submitter ?? event.target.querySelector("button[type=submit]");
  if (await call(button, "タスク作成", "/api/task/create", body)) {
    $("task-name").value = "";
    reloadTasks();
  }
});

reloadEl.addEventListener("click", reloadAll);

// The device time is rendered once by SSI; from there the clock ticks locally.
(() => {
  const timeEl = $("device-time");
  const matched = timeEl.textContent
    .trim()
    .match(/^(\d{4})-(\d{2})-(\d{2}) (\d{2}):(\d{2}):(\d{2})$/);
  if (matched === null) {
    timeEl.textContent = "デバイス時刻: 不明";
    return;
  }
  const [, year, month, day, hour, minute, second] = matched.map(Number);
  const deviceTime = new Date(year, month - 1, day, hour, minute, second).getTime();
  const loadedAt = Date.now();
  const pad = (value) => String(value).padStart(2, "0");
  const tick = () => {
    const now = new Date(deviceTime + (Date.now() - loadedAt));
    timeEl.textContent =
      `デバイス時刻: ${now.getFullYear()}-${pad(now.getMonth() + 1)}-${pad(now.getDate())} ` +
      `${pad(now.getHours())}:${pad(now.getMinutes())}:${pad(now.getSeconds())}`;
  };
  tick();
  setInterval(tick, 1000);
})();

reloadAll();
setInterval(() => {
  if (document.visibilityState === "visible") {
    reloadAll();
  }
}, RELOAD_INTERVAL_MS);
