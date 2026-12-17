/* Shared utilities for FLAT Syntax Lab.
   Page scripts call postJson / renderStatusBanner / initTabs; these helpers also report to the
   workspace shell (window.Workspace, see workspace.js) so every real request and result shows up in
   the bottom panel. */

function escHtml(str) {
  return String(str ?? "")
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;")
    .replace(/'/g, "&#39;");
}

function icon(id, extra) {
  return `<svg class="ic${extra ? " " + extra : ""}" aria-hidden="true"><use href="#${id}"/></svg>`;
}

async function postJson(url, payload) {
  const ws = window.Workspace;
  const t0 = performance.now();
  if (ws) ws.busy(1);
  let res;
  let data;
  try {
    res = await fetch(url, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(payload),
    });
    const text = await res.text();
    try {
      data = JSON.parse(text);
    } catch (e) {
      throw new Error(`HTTP ${res.status}: the server did not return JSON.`);
    }
  } catch (err) {
    if (ws) {
      ws.busy(-1);
      ws.logRequest({ url, payload, error: err.message, ms: performance.now() - t0, unreachable: !res });
    }
    throw err;
  }
  if (ws) {
    ws.busy(-1);
    ws.logRequest({ url, payload, status: res.status, ok: res.ok, data, ms: performance.now() - t0 });
  }
  if (!res.ok && !data.error) {
    throw new Error(`HTTP ${res.status}`);
  }
  return data;
}

function resultLabel(container) {
  if (container.dataset && container.dataset.resultLabel) return container.dataset.resultLabel;
  const panel = container.closest('[role="tabpanel"]');
  if (panel) {
    const tab = document.getElementById(panel.getAttribute("aria-labelledby"));
    if (tab && !tab.closest("#panel")) return tab.textContent.replace(/^\s*\d+\.\s*/, "").trim();
  }
  const h1 = document.querySelector("h1");
  return h1 ? h1.textContent.trim() : document.title;
}

function renderStatusBanner(container, isOk, badgeText, messageText) {
  const cls = isOk === null ? "is-info" : isOk ? "is-ok" : "is-err";
  const badgeCls = isOk === null ? "is-neutral" : isOk ? "is-ok" : "is-err";
  const ic = isOk === null ? "i-info" : isOk ? "i-check" : "i-error";
  container.innerHTML = `
    <div class="status-banner ${cls}" role="status" aria-live="polite">
      <span class="status-badge ${badgeCls}">${icon(ic)}${escHtml(badgeText)}</span>
      <span>${escHtml(messageText)}</span>
    </div>
  `;

  const ws = window.Workspace;
  if (!ws || !container.id) return;
  const label = resultLabel(container);
  ws.result({ key: container.id, label, ok: isOk, badge: badgeText, message: messageText });
  if (container.hasAttribute("data-skip-problems")) return;
  let severity = null;
  if (isOk === false && /ERROR|FAILED|ENGINE|NETWORK|INVALID/i.test(badgeText)) severity = "error";
  else if (isOk === false && /UNRECOGNIZED/i.test(badgeText)) severity = "warning";
  ws.setProblems(
    "status:" + container.id,
    severity ? [{ severity, message: `${badgeText}: ${messageText}`, source: label }] : []
  );
}

/* Grammar / rule highlighting. Returns HTML; text is escaped token by token. */
const RULE_TOKEN_RE = /(\s+)|('[^']*')|(->|→)|(\|)|(\beps\b|ε)|([A-Z][A-Za-z0-9_]*)|([a-z0-9_]+)|([\s\S])/gu;
function tokenizeRule(line) {
  const out = [];
  RULE_TOKEN_RE.lastIndex = 0;
  let m;
  while ((m = RULE_TOKEN_RE.exec(line)) !== null) {
    if (m[0] === "") { RULE_TOKEN_RE.lastIndex++; continue; }
    let cls = "tk-t";
    if (m[1]) cls = null;
    else if (m[2]) cls = "tk-str";
    else if (m[3]) cls = "tk-op";
    else if (m[4]) cls = "tk-pun";
    else if (m[5]) cls = "tk-kw";
    else if (m[6]) cls = "tk-nt";
    out.push({ s: m.index, e: m.index + m[0].length, cls });
  }
  return out;
}
function hlRule(line) {
  return tokenizeRule(String(line ?? ""))
    .map((t) => {
      const text = escHtml(String(line).slice(t.s, t.e));
      return t.cls ? `<span class="${t.cls}">${text}</span>` : text;
    })
    .join("");
}

function tabLabel(tab) {
  return tab.textContent.replace(/^\s*\d+\.\s*/, "").trim();
}

/* WAI-ARIA tabs. Roots with data-deeplink mirror the selected tab in location.hash and tell the
   workspace (breadcrumb, status bar, explorer) which tool is open. */
function initTabs(rootSelector, onChange) {
  const root = typeof rootSelector === "string" ? document.querySelector(rootSelector) : rootSelector;
  if (!root) return;
  const tabs = Array.from(root.querySelectorAll('[role="tab"]'));
  const panels = Array.from(root.querySelectorAll('[role="tabpanel"]'));
  const deep = root.hasAttribute("data-deeplink");

  function activate(tab, shouldFocus, fromHash) {
    tabs.forEach((t) => {
      const selected = t === tab;
      t.setAttribute("aria-selected", String(selected));
      t.tabIndex = selected ? 0 : -1;
    });
    panels.forEach((p) => {
      p.hidden = p.getAttribute("aria-labelledby") !== tab.id;
    });
    if (shouldFocus) tab.focus();
    if (deep) {
      if (!fromHash) {
        try { history.replaceState(null, "", "#" + tab.id); } catch (e) {}
      }
      if (window.Workspace) window.Workspace.setTool(tab.id, tabLabel(tab));
    }
    if (typeof onChange === "function") onChange(tab.id);
  }

  tabs.forEach((tab, idx) => {
    tab.tabIndex = tab.getAttribute("aria-selected") === "true" ? 0 : -1;
    tab.addEventListener("click", () => activate(tab, false, false));
    tab.addEventListener("keydown", (e) => {
      let nextIdx = -1;
      if (e.key === "ArrowRight") nextIdx = (idx + 1) % tabs.length;
      else if (e.key === "ArrowLeft") nextIdx = (idx - 1 + tabs.length) % tabs.length;
      else if (e.key === "Home") nextIdx = 0;
      else if (e.key === "End") nextIdx = tabs.length - 1;
      if (nextIdx !== -1) {
        e.preventDefault();
        activate(tabs[nextIdx], true, false);
      }
    });
  });

  if (deep) {
    const fromLocation = () => {
      let id = "";
      try { id = decodeURIComponent(location.hash.slice(1)); } catch (e) {}
      const match = tabs.find((t) => t.id === id);
      if (match) activate(match, false, true);
      return Boolean(match);
    };
    window.addEventListener("hashchange", fromLocation);
    // A deep link such as /unit4#u4-tab-tm makes the browser scroll the tab into view and hide the
    // page header; start from the top of the editor instead.
    const toTop = () => { const m = document.getElementById("main-content"); if (m) m.scrollTop = 0; };
    window.addEventListener("load", toTop, { once: true });
    if (fromLocation()) toTop();
    else {
      const sel = tabs.find((t) => t.getAttribute("aria-selected") === "true") || tabs[0];
      if (sel && window.Workspace) window.Workspace.setTool(sel.id, tabLabel(sel));
    }
  }
}

document.addEventListener("DOMContentLoaded", () => {
  document.querySelectorAll("[data-hl]").forEach((el) => {
    el.innerHTML = hlRule(el.textContent);
  });
});
