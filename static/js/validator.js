document.addEventListener("DOMContentLoaded", () => {
  initTabs("#validator-inspector");

  const codeEl = document.getElementById("validator-code");
  const runBtn = document.getElementById("validate-btn");
  const clearBtn = document.getElementById("clear-btn");
  const statusEl = document.getElementById("validator-status");
  const errBox = document.getElementById("validator-errors-box");
  const tbody = document.getElementById("tokens-tbody");
  const svgBox = document.getElementById("validator-svg-box");
  const traceList = document.getElementById("grammar-trace-list");
  const summaryPill = document.getElementById("token-summary-pill");

  async function runValidation() {
    renderStatusBanner(statusEl, null, "RUNNING", "Running C++ lexer and recursive-descent parser…");
    try {
      const data = await postJson("/api/validator", { code: codeEl.value });
      if (!data.ok) {
        renderStatusBanner(statusEl, false, "ERROR", data.error || "Engine failure.");
        return;
      }

      summaryPill.textContent = `${data.token_count} token(s)`;

      if (data.valid) {
        renderStatusBanner(
          statusEl,
          true,
          "VALID",
          `All ${data.statements.length} statement(s) conform to the supported grammar.`
        );
        errBox.innerHTML = "";
      } else {
        const errCount = (data.errors || []).length;
        renderStatusBanner(
          statusEl,
          false,
          "INVALID",
          `Detected ${errCount} syntax error(s). Review diagnostics below.`
        );
        errBox.innerHTML = (data.errors || [])
          .map(
            (e) => `
          <div class="status-banner is-err" style="margin-bottom:0.5rem;">
            <span class="status-badge is-err">L${e.line}:${e.col}</span>
            <div>
              <div><strong>${escHtml(e.message)}</strong></div>
              <div class="field-hint">Expected: <span class="mono-pill">${escHtml(e.expected)}</span> • Found: <span class="mono-pill">${escHtml(e.found)}</span></div>
              <div class="field-hint">${escHtml(e.hint)}</div>
            </div>
          </div>`
          )
          .join("");
      }

      // Render token table
      if (!data.tokens || data.tokens.length === 0) {
        tbody.innerHTML = `<tr><td colspan="5">No tokens found.</td></tr>`;
      } else {
        tbody.innerHTML = data.tokens
          .map(
            (t) => `
          <tr>
            <td class="mono">${t.index}</td>
            <td class="mono"><strong>${escHtml(t.lexeme)}</strong></td>
            <td class="mono">${escHtml(t.type)}</td>
            <td class="mono">${t.line}:${t.col}</td>
            <td>${escHtml(t.note)}</td>
          </tr>`
          )
          .join("");
      }

      // Render Parse Tree SVG
      svgBox.innerHTML = data.svg
        ? data.svg
        : `<span class="field-hint">Graphviz SVG unavailable.</span>`;

      // Render Grammar Trace
      const trace = data.grammar_trace || [];
      traceList.innerHTML = trace.length
        ? trace.map((r, i) => `<li>${i + 1}. ${escHtml(r)}</li>`).join("")
        : `<li>No grammar productions applied.</li>`;
    } catch (err) {
      renderStatusBanner(statusEl, false, "NETWORK ERROR", err.message);
    }
  }

  runBtn.addEventListener("click", runValidation);
  clearBtn.addEventListener("click", () => {
    codeEl.value = "";
    codeEl.focus();
  });

  document.querySelectorAll(".preset-btn").forEach((btn) => {
    btn.addEventListener("click", () => {
      codeEl.value = btn.getAttribute("data-code") || "";
      runValidation();
    });
  });

  runValidation();
});
