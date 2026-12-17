/* Workspace shell: activity bar, side bar views, editor tabs, breadcrumbs, bottom panel and status bar.
   Everything shown in the panel and status bar comes from real events: requests made by postJson,
   results rendered by renderStatusBanner, diagnostics reported by pages, and GET /api/health. */
(function () {
  "use strict";

  const store = (kind) => ({
    get(k, d) { try { const v = window[kind].getItem(k); return v === null ? d : v; } catch (e) { return d; } },
    set(k, v) { try { window[kind].setItem(k, v); } catch (e) {} },
    del(k) { try { window[kind].removeItem(k); } catch (e) {} },
  });
  const local = store("localStorage");
  const session = store("sessionStorage");
  const $ = (sel, root = document) => root.querySelector(sel);
  const $$ = (sel, root = document) => Array.from(root.querySelectorAll(sel));
  const LAYOUT_PREFIX = "flat-lab-layout-";
  const SMALL = window.matchMedia("(max-width: 900px)");

  const state = {
    logs: [], terminal: [], results: new Map(), problems: new Map(),
    busy: 0, health: null, healthListeners: [], pageId: document.body.dataset.page,
    nav: [], toolId: null, panelTab: "results",
  };
  const MAX_LOG = 200;

  let ide, panelEl, views, ptabs;

  /* ───────── helpers ───────── */
  const clock = () => new Date().toLocaleTimeString([], { hour12: false });
  function fmtBytes(n) { return n < 1024 ? `${n} B` : `${(n / 1024).toFixed(1)} KB`; }

  function summarize(value) {
    if (Array.isArray(value)) return value.map(summarize);
    if (value && typeof value === "object") {
      const out = {};
      Object.keys(value).forEach((k) => {
        const v = value[k];
        if (typeof v === "string" && /(^|_)svg$/.test(k)) out[k] = `[SVG, ${fmtBytes(v.length)}]`;
        else if (typeof v === "string" && /(^|_)dot$/.test(k)) out[k] = `[Graphviz DOT, ${v.length} chars]`;
        else out[k] = summarize(v);
      });
      return out;
    }
    return value;
  }
  function pretty(obj) {
    let s = JSON.stringify(summarize(obj), null, 2);
    if (s.length > 12000) s = s.slice(0, 12000) + "\n… (truncated for display)";
    return s;
  }
  function shellQuote(s) { return `'${String(s).replace(/'/g, `'\\''`)}'`; }

  /* ───────── layout ───────── */
  function setSidebar(open, view) {
    if (view) {
      local.set(LAYOUT_PREFIX + "view", view);
      $$("[data-view-panel]").forEach((p) => { p.hidden = p.dataset.viewPanel !== view; });
    }
    ide.dataset.sidebar = open ? "open" : "closed";
    $("#scrim").hidden = !open;
    if (!SMALL.matches) local.set(LAYOUT_PREFIX + "sidebar", open ? "open" : "closed");
    const active = local.get(LAYOUT_PREFIX + "view", "explorer");
    $$(".ab-item[data-view]").forEach((b) => b.setAttribute("aria-pressed", String(open && b.dataset.view === active)));
  }
  function currentView() { return local.get(LAYOUT_PREFIX + "view", "explorer"); }
  function toggleView(view) {
    const open = ide.dataset.sidebar === "open";
    if (open && currentView() === view) setSidebar(false, view);
    else setSidebar(true, view);
  }
  function setPanel(open, tab) {
    ide.dataset.panel = open ? "open" : "closed";
    local.set(LAYOUT_PREFIX + "panel", open ? "open" : "closed");
    if (tab) selectPanelTab(tab);
  }
  function selectPanelTab(name) {
    state.panelTab = name;
    ptabs.forEach((t) => {
      const sel = t.id === "ptab-" + name;
      t.setAttribute("aria-selected", String(sel));
      t.tabIndex = sel ? 0 : -1;
    });
    $$(".pview").forEach((v) => { v.hidden = v.id !== "pview-" + name; });
  }

  function initLayout() {
    const savedSidebar = local.get(LAYOUT_PREFIX + "sidebar", "open");
    const panelDefault = window.innerHeight >= 720 && window.innerWidth >= 700 ? "open" : "closed";
    const savedPanel = local.get(LAYOUT_PREFIX + "panel", panelDefault);
    const savedH = parseInt(local.get(LAYOUT_PREFIX + "panel-h", ""), 10);
    if (savedH) document.documentElement.style.setProperty("--panel-h", savedH + "px");

    setSidebar(!SMALL.matches && savedSidebar === "open", currentView());
    ide.dataset.panel = savedPanel === "open" ? "open" : "closed";
    selectPanelTab("results");

    $$(".ab-item[data-view]").forEach((b) => b.addEventListener("click", () => toggleView(b.dataset.view)));
    $("#sb-toggle-sidebar").addEventListener("click", () => setSidebar(ide.dataset.sidebar !== "open", currentView()));
    $("#scrim").addEventListener("click", () => setSidebar(false));
    $("#sb-toggle-panel").addEventListener("click", () => setPanel(ide.dataset.panel !== "open"));
    $("#panel-close").addEventListener("click", () => setPanel(false));
    $("#sb-problems").addEventListener("click", () => { setPanel(true, "problems"); });
    SMALL.addEventListener("change", () => setSidebar(!SMALL.matches && local.get(LAYOUT_PREFIX + "sidebar", "open") === "open", currentView()));

    // Panel tabs (own keyboard handling; deep-linking is not used here).
    ptabs.forEach((t, i) => {
      t.addEventListener("click", () => selectPanelTab(t.id.replace("ptab-", "")));
      t.addEventListener("keydown", (e) => {
        const map = { ArrowRight: 1, ArrowLeft: -1 };
        if (!(e.key in map)) return;
        e.preventDefault();
        const n = ptabs[(i + map[e.key] + ptabs.length) % ptabs.length];
        n.focus();
        selectPanelTab(n.id.replace("ptab-", ""));
      });
    });
    $("#panel-clear").addEventListener("click", clearActivePanel);

    // Panel resize (pointer + keyboard)
    const handle = $("#panel-resize");
    const group = $(".editor-group");
    const applyH = (h) => {
      const max = Math.max(120, group.getBoundingClientRect().height - 140);
      h = Math.round(Math.min(Math.max(h, 90), max));
      document.documentElement.style.setProperty("--panel-h", h + "px");
      local.set(LAYOUT_PREFIX + "panel-h", String(h));
    };
    handle.addEventListener("pointerdown", (e) => {
      handle.setPointerCapture(e.pointerId);
      handle.classList.add("is-dragging");
      const move = (ev) => applyH(group.getBoundingClientRect().bottom - ev.clientY);
      const up = () => {
        handle.classList.remove("is-dragging");
        handle.removeEventListener("pointermove", move);
        handle.removeEventListener("pointerup", up);
      };
      handle.addEventListener("pointermove", move);
      handle.addEventListener("pointerup", up);
    });
    handle.addEventListener("keydown", (e) => {
      if (e.key !== "ArrowUp" && e.key !== "ArrowDown") return;
      e.preventDefault();
      applyH(panelEl.getBoundingClientRect().height + (e.key === "ArrowUp" ? 24 : -24));
    });

    // Shortcuts
    document.addEventListener("keydown", (e) => {
      const mod = e.ctrlKey || e.metaKey;
      if (!mod || e.altKey) return;
      const k = e.key.toLowerCase();
      if (k === "b" && !e.shiftKey) { e.preventDefault(); setSidebar(ide.dataset.sidebar !== "open", currentView()); }
      else if (k === "j" && !e.shiftKey) { e.preventDefault(); setPanel(ide.dataset.panel !== "open"); }
      else if (k === "f" && e.shiftKey) { e.preventDefault(); setSidebar(true, "search"); $("#nav-search-input").focus(); }
    });
  }

  /* ───────── explorer, tabs, breadcrumbs ───────── */
  function initExplorer() {
    $$(".twisty").forEach((btn) => {
      const list = document.getElementById(btn.getAttribute("aria-controls"));
      const key = "flat-lab-tree-" + btn.getAttribute("aria-controls");
      const saved = local.get(key, null);
      if (saved !== null && !btn.closest(".is-active")) {
        btn.setAttribute("aria-expanded", saved);
        list.hidden = saved !== "true";
      }
      btn.addEventListener("click", () => {
        const open = btn.getAttribute("aria-expanded") !== "true";
        btn.setAttribute("aria-expanded", String(open));
        list.hidden = !open;
        local.set(key, String(open));
      });
    });
    const head = $(".sb-section-head");
    head.addEventListener("click", () => {
      const open = head.getAttribute("aria-expanded") !== "true";
      head.setAttribute("aria-expanded", String(open));
      document.getElementById(head.getAttribute("aria-controls")).hidden = !open;
    });
    const syncDocs = () => {
      const on = state.pageId === "index" && location.hash === "#documentation";
      const docs = $("#tree-docs");
      if (on) docs.setAttribute("aria-current", "location"); else docs.removeAttribute("aria-current");
      docs.closest(".tree-row").classList.toggle("is-active", on);
      $("#ab-docs").classList.toggle("is-current", on);
    };
    syncDocs();
    window.addEventListener("hashchange", syncDocs);
  }

  function setTool(id, label) {
    state.toolId = id;
    $$(".tool-link").forEach((a) => {
      const on = a.dataset.tab === id && a.dataset.page === state.pageId;
      if (on) a.setAttribute("aria-current", "true"); else a.removeAttribute("aria-current");
    });
    const crumb = $("#crumb-tool");
    crumb.innerHTML = label
      ? `<svg class="ic sep" aria-hidden="true"><use href="#i-chevron"/></svg><span class="crumb-tool">${escHtml(label)}</span>`
      : "";
    const sbTool = $("#sb-tool");
    sbTool.textContent = label || "";
  }

  function initTabsBar() {
    const bar = $("#editor-tabs");
    let open;
    try { open = JSON.parse(session.get("flat-lab-open", "[]")); } catch (e) { open = []; }
    open = open.filter((id) => state.nav.some((n) => n.id === id));
    if (!open.includes(state.pageId) && state.nav.some((n) => n.id === state.pageId)) open.push(state.pageId);
    session.set("flat-lab-open", JSON.stringify(open));

    // Recently visited pages (for the Overview page)
    let recent;
    try { recent = JSON.parse(local.get("flat-lab-recent", "[]")); } catch (e) { recent = []; }
    recent = [state.pageId, ...recent.filter((id) => id !== state.pageId)].slice(0, 6);
    local.set("flat-lab-recent", JSON.stringify(recent));

    function render() {
      bar.innerHTML = open.map((id) => {
        const item = state.nav.find((n) => n.id === id);
        const active = id === state.pageId;
        return `<div class="etab${active ? " is-active" : ""}" data-id="${id}">
          <a class="etab-link" href="${item.href}" ${active ? 'aria-current="page"' : ""}>
            ${icon(id === "index" ? "i-home" : id === "validator" ? "i-check-circle" : "i-file", "ic-file")}
            <span class="etab-label">${escHtml(item.label)}</span>
          </a>
          <button type="button" class="etab-close" aria-label="Close ${escHtml(item.label)}" ${open.length === 1 ? "disabled" : ""}>${icon("i-close")}</button>
        </div>`;
      }).join("");
      $$(".etab", bar).forEach((tab) => {
        $(".etab-close", tab).addEventListener("click", () => {
          const id = tab.dataset.id;
          const idx = open.indexOf(id);
          open.splice(idx, 1);
          session.set("flat-lab-open", JSON.stringify(open));
          if (id === state.pageId) {
            const next = state.nav.find((n) => n.id === (open[idx] || open[idx - 1] || "index"));
            location.href = next.href;
          } else render();
        });
      });
      const act = $(".etab.is-active", bar);
      if (act && act.scrollIntoView) act.scrollIntoView({ block: "nearest", inline: "nearest" });
    }
    render();
  }

  /* ───────── search view ───────── */
  function initSearch() {
    const input = $("#nav-search-input");
    const list = $("#nav-search-results");
    const entries = [];
    state.nav.forEach((n) => {
      entries.push({ label: n.label, path: "", href: n.href });
      (n.tools || []).forEach(([id, label]) => entries.push({ label, path: n.label, href: `${n.href}#${id}` }));
    });
    entries.push({ label: "Documentation", path: "Overview", href: $("#ab-docs").getAttribute("href") });

    function run() {
      const terms = input.value.toLowerCase().split(/\s+/).filter(Boolean);
      if (!terms.length) { list.innerHTML = ""; return; }
      const hits = entries.filter((e) => terms.every((t) => (e.label + " " + e.path).toLowerCase().includes(t)));
      list.innerHTML = hits.length
        ? hits.map((h) => `<li><a href="${h.href}">${escHtml(h.label)}${h.path ? `<span class="sr-path">${escHtml(h.path)}</span>` : ""}</a></li>`).join("")
        : `<li class="sr-empty">No units or tools match “${escHtml(input.value)}”.</li>`;
    }
    input.addEventListener("input", run);
    input.addEventListener("keydown", (e) => {
      const first = $("a", list);
      if (e.key === "Enter" && first) { location.href = first.getAttribute("href"); }
      else if (e.key === "ArrowDown" && first) { e.preventDefault(); first.focus(); }
      else if (e.key === "Escape") { input.value = ""; run(); }
    });
    list.addEventListener("keydown", (e) => {
      const links = $$("a", list);
      const i = links.indexOf(document.activeElement);
      if (e.key === "ArrowDown" && links[i + 1]) { e.preventDefault(); links[i + 1].focus(); }
      else if (e.key === "ArrowUp") { e.preventDefault(); (links[i - 1] || input).focus(); }
    });
  }

  /* ───────── settings view ───────── */
  function initSettings() {
    const theme = document.documentElement.getAttribute("data-theme") || "dark";
    $$('input[name="theme"]').forEach((r) => {
      r.checked = r.value === theme;
      r.addEventListener("change", () => {
        document.documentElement.setAttribute("data-theme", r.value);
        local.set("flat-lab-theme", r.value);
      });
    });
    const auto = $("#set-auto-problems");
    auto.checked = local.get("flat-lab-auto-problems", "true") === "true";
    auto.addEventListener("change", () => local.set("flat-lab-auto-problems", String(auto.checked)));
    $("#set-reset-layout").addEventListener("click", () => {
      try {
        Object.keys(localStorage).filter((k) => k.startsWith(LAYOUT_PREFIX) || k.startsWith("flat-lab-tree-")).forEach((k) => localStorage.removeItem(k));
      } catch (e) {}
      location.reload();
    });
  }

  /* ───────── panel rendering ───────── */
  function renderProblems() {
    const all = [];
    state.problems.forEach((list, source) => list.forEach((p) => all.push({ ...p, _src: source })));
    const errors = all.filter((p) => p.severity === "error").length;
    const warns = all.filter((p) => p.severity === "warning").length;
    const badge = $("#problems-count");
    badge.hidden = errors + warns === 0;
    badge.textContent = String(errors + warns);
    badge.classList.toggle("is-warn", errors === 0);
    $("#sb-err-count").textContent = String(errors);
    $("#sb-warn-count").textContent = String(warns);

    const view = $("#pview-problems");
    if (!all.length) { view.innerHTML = `<p class="pv-empty">No problems reported by the engine or this page.</p>`; return; }
    view.innerHTML = all.map((p, i) => {
      const where = p.line ? `L${p.line}:${p.col}` : "";
      const body = `${icon(p.severity === "error" ? "i-error" : "i-warn", p.severity === "error" ? "p-err" : "p-warn")}
        <span><span class="p-msg">${escHtml(p.message)}</span><span class="p-src">${escHtml([p.source, where].filter(Boolean).join(" · "))}</span>
        ${p.hint ? `<span class="p-hint">${escHtml(p.hint)}</span>` : ""}</span>`;
      return `<div class="problem">${p.reveal ? `<button type="button" class="problem-hit" data-i="${i}">${body}</button>` : body}</div>`;
    }).join("");
    $$(".problem-hit", view).forEach((b) => b.addEventListener("click", () => all[Number(b.dataset.i)].reveal()));
  }

  function renderResults() {
    const view = $("#pview-results");
    if (!state.results.size) { view.innerHTML = `<p class="pv-empty">No results yet. Run a tool in the editor to see its latest outcome here.</p>`; return; }
    view.innerHTML = Array.from(state.results.values()).map((r) => {
      const cls = r.ok === null ? "is-info" : r.ok ? "is-ok" : "is-err";
      return `<div class="result-row"><span class="r-label">${escHtml(r.label)}</span><span class="r-badge ${cls}">${escHtml(r.badge)}</span><span class="r-msg">${escHtml(r.message)}</span><span class="r-time">${r.time}</span></div>`;
    }).join("");
  }

  function appendOutput(entry) {
    const view = $("#pview-output");
    if (!state.logs.length) view.innerHTML = "";
    const stick = view.parentElement.scrollTop + view.parentElement.clientHeight >= view.parentElement.scrollHeight - 30;
    const d = document.createElement("details");
    d.className = "log-entry";
    const act = [entry.payload.action, entry.payload.mode, entry.payload.simulator].filter(Boolean).join(" · ");
    const status = entry.error ? `failed · ${Math.round(entry.ms)} ms` : `${entry.status} · ${Math.round(entry.ms)} ms`;
    d.innerHTML = `<summary><span class="log-time">${entry.time}</span><span class="log-method">POST</span><span class="log-url">${escHtml(entry.url)}</span><span class="log-act">${escHtml(act)}</span><span class="log-status${entry.error || !entry.ok ? " is-err" : ""}">${escHtml(status)}</span></summary>
      <div class="log-body"><div><h4>Request</h4><pre>${escHtml(JSON.stringify(entry.payload, null, 2))}</pre></div>
      <div><h4>${entry.error ? "Error" : "Response"}</h4><pre>${escHtml(entry.error || pretty(entry.data))}</pre></div></div>`;
    view.appendChild(d);
    if (state.logs.length > MAX_LOG) { view.firstElementChild.remove(); state.logs.shift(); }
    if (stick) view.parentElement.scrollTop = view.parentElement.scrollHeight;
  }

  function appendTerminal(entry) {
    const view = $("#pview-terminal");
    if (!state.terminal.length) {
      view.innerHTML = `<p class="pv-note">Read-only. These are the curl equivalents of the requests this page has sent; nothing is executed here.</p>`;
    }
    const cmd = `curl -X POST ${location.origin}${entry.url} -H 'Content-Type: application/json' -d ${shellQuote(JSON.stringify(entry.payload))}`;
    const row = document.createElement("div");
    row.className = "term-line";
    row.innerHTML = `<code>${escHtml(cmd)}</code><button type="button" class="icon-btn" title="Copy command" aria-label="Copy command">${icon("i-copy")}</button>`;
    $("button", row).addEventListener("click", () => { if (navigator.clipboard) navigator.clipboard.writeText(cmd).catch(() => {}); });
    view.appendChild(row);
    state.terminal.push(cmd);
    if (state.terminal.length > MAX_LOG) { view.children[1].remove(); state.terminal.shift(); }
  }

  function clearActivePanel() {
    const tab = state.panelTab;
    if (tab === "problems") { state.problems.clear(); renderProblems(); }
    else if (tab === "results") { state.results.clear(); renderResults(); }
    else if (tab === "output") { state.logs = []; $("#pview-output").innerHTML = `<p class="pv-empty">Output cleared.</p>`; }
    else if (tab === "terminal") { state.terminal = []; $("#pview-terminal").innerHTML = `<p class="pv-empty">Terminal cleared.</p>`; }
  }

  /* ───────── status bar & health ───────── */
  function setHealth(stateName, text, title) {
    const el = $("#sb-health");
    el.dataset.state = stateName;
    $("#sb-health-text").textContent = text;
    if (title) el.title = title;
  }

  async function checkHealth() {
    try {
      const res = await fetch("/api/health", { cache: "no-store" });
      const h = await res.json();
      state.health = { reachable: true, ...h };
      const problems = [];
      if (!h.cpp_engine_built) problems.push({ severity: "error", source: "Backend", message: "C++ engine binary not found. Compile it with g++ (see README) so analysis requests can run." });
      if (!h.graphviz_available) problems.push({ severity: "warning", source: "Backend", message: "Graphviz `dot` was not found. Automata diagrams and parse trees will not render." });
      state.problems.set("health", problems);
      renderProblems();
      if (!h.cpp_engine_built) setHealth("err", "C++ engine: not built", "GET /api/health reports no compiled engine");
      else if (!h.graphviz_available) setHealth("warn", "C++ engine ready · Graphviz missing", "GET /api/health");
      else setHealth("ok", "C++ engine · Graphviz ready", "GET /api/health");
    } catch (e) {
      state.health = { reachable: false };
      setHealth("err", "Backend unreachable", "GET /api/health failed");
      state.problems.set("health", [{ severity: "error", source: "Backend", message: "Cannot reach the Flask server (GET /api/health failed). Is app.py still running?" }]);
      renderProblems();
    }
    state.healthListeners.forEach((fn) => fn(state.health));
  }

  /* ───────── public API ───────── */
  const Workspace = {
    busy(delta) {
      state.busy = Math.max(0, state.busy + delta);
      const el = $("#sb-state");
      el.dataset.busy = String(state.busy > 0);
      el.textContent = state.busy > 0 ? "Running…" : state.lastFailed ? "Last request failed" : "Ready";
    },
    logRequest({ url, payload, status, ok, data, error, ms, unreachable }) {
      const entry = { url, payload, status, ok, data, error, ms, time: clock() };
      state.lastFailed = Boolean(error) || (ok === false);
      state.logs.push(entry);
      appendOutput(entry);
      appendTerminal(entry);
      if (unreachable) {
        setHealth("err", "Backend unreachable", `${url} could not be reached`);
        state.problems.set("network", [{ severity: "error", source: "Backend", message: `Request to ${url} failed: ${error}` }]);
        renderProblems();
        if (local.get("flat-lab-auto-problems", "true") === "true" && ide.dataset.panel === "open") selectPanelTab("problems");
      } else if (state.problems.has("network")) {
        state.problems.delete("network");
        renderProblems();
      }
      if (data && !error) {
        const missing = [];
        Object.keys(data).forEach((k) => {
          if (/(^|_)dot$/.test(k) && typeof data[k] === "string" && data[k] && !data[k.replace(/dot$/, "svg")]) missing.push(k);
        });
        (Array.isArray(data.trees) ? data.trees : []).forEach((t, i) => { if (t && t.dot && !t.svg) missing.push(`trees[${i}].dot`); });
        if (missing.length) {
          state.problems.set("graphviz:" + url, [{ severity: "warning", source: "Graphviz", message: `${url} returned a diagram (${missing.join(", ")}) but no SVG was rendered.` }]);
        } else state.problems.delete("graphviz:" + url);
        renderProblems();
      }
    },
    result({ key, label, ok, badge, message }) {
      state.results.set(key, { label, ok, badge, message, time: clock() });
      renderResults();
    },
    setProblems(source, list) {
      if (list && list.length) state.problems.set(source, list); else state.problems.delete(source);
      renderProblems();
      if (list && list.some((p) => p.severity === "error") && local.get("flat-lab-auto-problems", "true") === "true" && ide.dataset.panel === "open") selectPanelTab("problems");
    },
    setCursor(line, col, selected) {
      const el = $("#sb-cursor");
      if (line == null) { el.hidden = true; return; }
      el.hidden = false;
      el.textContent = `Ln ${line}, Col ${col}${selected ? ` (${selected} selected)` : ""}`;
    },
    setTool,
    setMode(text) { $("#sb-mode").textContent = text || ""; },
    openPanel(tab) { setPanel(true, tab); },
    onHealth(fn) { state.healthListeners.push(fn); if (state.health) fn(state.health); },
    recent() { try { return JSON.parse(local.get("flat-lab-recent", "[]")); } catch (e) { return []; } },
    nav() { return state.nav; },
  };
  window.Workspace = Workspace;

  document.addEventListener("DOMContentLoaded", () => {
    ide = $("#ide");
    panelEl = $("#panel");
    ptabs = $$(".ptab");
    try { state.nav = JSON.parse($("#flat-nav").textContent); } catch (e) { state.nav = []; }

    initLayout();
    initExplorer();
    initTabsBar();
    initSearch();
    initSettings();
    renderProblems();
    renderResults();
    $("#pview-output").innerHTML = `<p class="pv-empty">No requests yet. Each call to the Flask API appears here with its request and response.</p>`;
    $("#pview-terminal").innerHTML = `<p class="pv-empty">No requests yet. Equivalent curl commands appear here after a tool runs.</p>`;

    checkHealth();
    setInterval(checkHealth, 30000);
    document.addEventListener("visibilitychange", () => { if (!document.hidden) checkHealth(); });
  });
})();
