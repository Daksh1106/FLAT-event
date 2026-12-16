/* Shared utilities for FLAT Syntax Lab */

function escHtml(str) {
  return String(str ?? "")
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;")
    .replace(/'/g, "&#39;");
}

async function postJson(url, payload) {
  const res = await fetch(url, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(payload),
  });
  const data = await res.json();
  if (!res.ok && !data.error) {
    throw new Error(`HTTP ${res.status}`);
  }
  return data;
}

function renderStatusBanner(container, isOk, badgeText, messageText) {
  const cls = isOk === null ? "is-info" : isOk ? "is-ok" : "is-err";
  const badgeCls = isOk === null ? "is-neutral" : isOk ? "is-ok" : "is-err";
  const icon = isOk === null ? "ℹ" : isOk ? "✓" : "✕";
  container.innerHTML = `
    <div class="status-banner ${cls}" role="status" aria-live="polite">
      <span class="status-badge ${badgeCls}">${icon} ${escHtml(badgeText)}</span>
      <span>${escHtml(messageText)}</span>
    </div>
  `;
}

function initTabs(rootSelector, onChange) {
  const root = typeof rootSelector === "string" ? document.querySelector(rootSelector) : rootSelector;
  if (!root) return;
  const tabs = Array.from(root.querySelectorAll('[role="tab"]'));
  const panels = Array.from(root.querySelectorAll('[role="tabpanel"]'));

  function activate(tab, shouldFocus) {
    tabs.forEach((t) => {
      const selected = t === tab;
      t.setAttribute("aria-selected", String(selected));
      t.tabIndex = selected ? 0 : -1;
    });
    panels.forEach((p) => {
      const match = p.getAttribute("aria-labelledby") === tab.id;
      p.hidden = !match;
    });
    if (shouldFocus) tab.focus();
    if (typeof onChange === "function") onChange(tab.id);
  }

  tabs.forEach((tab, idx) => {
    tab.tabIndex = tab.getAttribute("aria-selected") === "true" ? 0 : -1;
    tab.addEventListener("click", () => activate(tab, false));
    tab.addEventListener("keydown", (e) => {
      let nextIdx = -1;
      if (e.key === "ArrowRight") nextIdx = (idx + 1) % tabs.length;
      else if (e.key === "ArrowLeft") nextIdx = (idx - 1 + tabs.length) % tabs.length;
      else if (e.key === "Home") nextIdx = 0;
      else if (e.key === "End") nextIdx = tabs.length - 1;
      if (nextIdx !== -1) {
        e.preventDefault();
        activate(tabs[nextIdx], true);
      }
    });
  });
}

document.addEventListener("DOMContentLoaded", () => {
  // Mobile nav toggle
  const navBtn = document.getElementById("nav-toggle-btn");
  const navEl = document.getElementById("primary-nav");
  if (navBtn && navEl) {
    navBtn.addEventListener("click", () => {
      const open = navEl.classList.toggle("is-open");
      navBtn.setAttribute("aria-expanded", String(open));
    });
  }

  // Theme toggle
  const themeBtn = document.getElementById("theme-toggle-btn");
  if (themeBtn) {
    function syncLabel() {
      const cur = document.documentElement.getAttribute("data-theme");
      themeBtn.textContent = cur === "light" ? "Dark" : "Light";
    }
    syncLabel();
    themeBtn.addEventListener("click", () => {
      const cur = document.documentElement.getAttribute("data-theme");
      const next = cur === "light" ? "dark" : "light";
      document.documentElement.setAttribute("data-theme", next);
      try {
        localStorage.setItem("flat-lab-theme", next);
      } catch (e) {}
      syncLabel();
    });
  }

  // Engine health check
  const healthBadge = document.getElementById("engine-health-badge");
  if (healthBadge) {
    fetch("/api/health")
      .then((r) => r.json())
      .then((d) => {
        if (d.cpp_engine_built && d.graphviz_available) {
          healthBadge.textContent = "C++ & DOT: Ready";
        } else {
          healthBadge.textContent = `C++:${d.cpp_engine_built ? "OK" : "Missing"} DOT:${d.graphviz_available ? "OK" : "Missing"}`;
        }
      })
      .catch(() => {
        healthBadge.textContent = "Engine: Offline";
      });
  }
});
