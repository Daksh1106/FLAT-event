/* Lightweight code editor: a <textarea> with line numbers, a syntax-highlight overlay and
   diagnostic markers. The textarea stays the source of truth, so `.value` and form behaviour are
   unchanged for page scripts. Highlighting is cosmetic; diagnostics always come from the C++ engine. */

const CPP_TOKEN_RE = /(\s+)|([A-Za-z_]\w*)|(\d+\.\d+|\d+)|('(?:[^'\\\n]|\\.)*'?)|([+\-*\/=])|([();])|([\s\S])/g;
const CPP_KEYWORDS = new Set(["int", "float", "char"]);

function tokenizeCpp(text) {
  const out = [];
  CPP_TOKEN_RE.lastIndex = 0;
  let m;
  while ((m = CPP_TOKEN_RE.exec(text)) !== null) {
    let cls = null;
    if (m[2]) cls = CPP_KEYWORDS.has(m[2]) ? "tk-kw" : "tk-id";
    else if (m[3]) cls = "tk-num";
    else if (m[4]) cls = "tk-str";
    else if (m[5]) cls = "tk-op";
    else if (m[6]) cls = "tk-pun";
    out.push({ s: m.index, e: m.index + m[0].length, cls });
  }
  return out;
}

function tokenizeGrammar(text) {
  const out = [];
  let offset = 0;
  text.split("\n").forEach((line) => {
    tokenizeRule(line).forEach((t) => out.push({ s: t.s + offset, e: t.e + offset, cls: t.cls }));
    offset += line.length + 1;
  });
  return out;
}

const EDITOR_LANGS = { cpp: tokenizeCpp, grammar: tokenizeGrammar };
const EDITOR_LINE_H = 20;

function initCodeEditor(ta, opts = {}) {
  if (ta._editor) return ta._editor;
  const tokenize = EDITOR_LANGS[opts.lang || ta.dataset.lang] || (() => []);
  const rows = Number(opts.rows || ta.dataset.rows || 10);

  const wrap = document.createElement("div");
  wrap.className = "ce";
  wrap.style.setProperty("--ce-h", `${rows * EDITOR_LINE_H + 18}px`);
  const gutter = document.createElement("div");
  gutter.className = "ce-gutter";
  gutter.setAttribute("aria-hidden", "true");
  const stack = document.createElement("div");
  stack.className = "ce-stack";
  const hl = document.createElement("pre");
  hl.className = "ce-hl";
  hl.setAttribute("aria-hidden", "true");
  const code = document.createElement("code");
  hl.appendChild(code);

  ta.parentNode.insertBefore(wrap, ta);
  stack.append(hl, ta);
  wrap.append(gutter, stack);
  ta.classList.add("ce-input");
  ta.removeAttribute("style");
  ta.setAttribute("wrap", "off");
  ta.setAttribute("spellcheck", "false");

  let markers = [];
  let lineCount = 0;

  function lineStarts(text) {
    const starts = [0];
    for (let i = 0; i < text.length; i++) if (text[i] === "\n") starts.push(i + 1);
    return starts;
  }

  function markerIndexes(text, starts) {
    const set = new Set();
    markers.forEach((mk) => {
      const ln = Math.min(Math.max(mk.line, 1), starts.length);
      const lineEnd = ln < starts.length ? starts[ln] - 1 : text.length;
      set.add(Math.min(starts[ln - 1] + Math.max(mk.col - 1, 0), lineEnd));
    });
    return set;
  }

  function render() {
    const text = ta.value;
    const starts = lineStarts(text);
    const marks = markerIndexes(text, starts);
    const tokens = tokenize(text);
    let html = "";
    let pos = 0;
    const emitPlain = (from, to) => {
      for (let i = from; i < to; i++) {
        const ch = text[i];
        if (!marks.has(i)) html += escHtml(ch);
        else if (ch === "\n") html += `<span class="tk-err"> </span>\n`;
        else html += `<span class="tk-err">${escHtml(ch)}</span>`;
      }
    };
    tokens.forEach((t) => {
      if (t.s > pos) emitPlain(pos, t.s);
      if (!t.cls) {
        emitPlain(t.s, t.e);
      } else {
        let hit = false;
        marks.forEach((idx) => { if (idx >= t.s && idx < t.e) hit = true; });
        const body = `<span class="${t.cls}">${escHtml(text.slice(t.s, t.e))}</span>`;
        html += hit ? `<span class="tk-err">${body}</span>` : body;
      }
      pos = t.e;
    });
    if (pos < text.length) emitPlain(pos, text.length);
    if (marks.has(text.length)) html += `<span class="tk-err"> </span>`;
    code.innerHTML = html + "\n";

    const n = starts.length;
    const errLines = new Set(markers.map((m) => m.line));
    const cur = currentLine();
    if (n !== lineCount) {
      gutter.innerHTML = Array.from({ length: n }, (_, i) => `<div>${i + 1}</div>`).join("");
      lineCount = n;
    }
    Array.from(gutter.children).forEach((el, i) => {
      el.classList.toggle("is-err", errLines.has(i + 1));
      el.classList.toggle("is-cur", i + 1 === cur && document.activeElement === ta);
    });
    syncScroll();
  }

  function currentLine() {
    return ta.value.slice(0, ta.selectionStart).split("\n").length;
  }

  function cursorInfo() {
    const before = ta.value.slice(0, ta.selectionStart);
    const line = before.split("\n").length;
    const col = before.length - before.lastIndexOf("\n");
    return { line, col, selected: Math.abs(ta.selectionEnd - ta.selectionStart) };
  }

  function reportCursor() {
    if (window.Workspace) {
      const c = cursorInfo();
      window.Workspace.setCursor(c.line, c.col, c.selected);
    }
    Array.from(gutter.children).forEach((el, i) => el.classList.toggle("is-cur", i + 1 === currentLine()));
  }

  function syncScroll() {
    hl.scrollTop = ta.scrollTop;
    hl.scrollLeft = ta.scrollLeft;
    gutter.scrollTop = ta.scrollTop;
  }

  ta.addEventListener("input", () => { markers = []; render(); reportCursor(); });
  ta.addEventListener("scroll", syncScroll);
  ["keyup", "click", "select", "focus"].forEach((ev) => ta.addEventListener(ev, reportCursor));
  ta.addEventListener("blur", () => {
    if (window.Workspace) window.Workspace.setCursor(null);
    Array.from(gutter.children).forEach((el) => el.classList.remove("is-cur"));
  });

  // Programmatic `.value = ...` (presets, Clear) does not fire `input`; keep the overlay in sync.
  const nativeValue = Object.getOwnPropertyDescriptor(HTMLTextAreaElement.prototype, "value");
  Object.defineProperty(ta, "value", {
    configurable: true,
    get() { return nativeValue.get.call(this); },
    set(v) { nativeValue.set.call(this, v); markers = []; render(); },
  });

  const api = {
    refresh: render,
    setMarkers(list) {
      markers = (list || []).filter((m) => Number.isFinite(m.line) && Number.isFinite(m.col));
      render();
    },
    reveal(line, col) {
      const starts = lineStarts(ta.value);
      const ln = Math.min(Math.max(line, 1), starts.length);
      const idx = starts[ln - 1] + Math.max((col || 1) - 1, 0);
      ta.focus();
      ta.setSelectionRange(idx, idx);
      ta.scrollTop = Math.max(0, (ln - 3) * EDITOR_LINE_H);
      syncScroll();
      reportCursor();
    },
  };
  ta._editor = api;
  render();
  return api;
}

document.addEventListener("DOMContentLoaded", () => {
  document.querySelectorAll("textarea[data-lang]").forEach((ta) => initCodeEditor(ta));
});
