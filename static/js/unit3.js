document.addEventListener("DOMContentLoaded", () => {
  const modeSel = document.getElementById("u3-mode");
  const exprIn = document.getElementById("u3-expr");
  const runBtn = document.getElementById("u3-run-btn");
  const statusEl = document.getElementById("u3-status");
  const rulesEl = document.getElementById("u3-grammar-rules");
  const derivEl = document.getElementById("u3-deriv-list");
  const treesBox = document.getElementById("u3-trees-container");
  const groupingPill = document.getElementById("u3-grouping-pill");

  function renderActiveGrammar() {
    if (modeSel.value === "ambiguous") {
      rulesEl.innerHTML = `
        <li>${hlRule("E → E + E | E - E | E * E | E / E")}</li>
        <li>${hlRule("E → ( E ) | id | num")}</li>
        <li class="field-hint">No precedence levels: + and * compete at the same nonterminal E.</li>
      `;
    } else {
      rulesEl.innerHTML = `
        <li>${hlRule("E → E + T | E - T | T")}</li>
        <li>${hlRule("T → T * F | T / F | F")}</li>
        <li>${hlRule("F → ( E ) | id | num")}</li>
        <li class="field-hint">Precedence: F (parens/atoms) &gt; T (*, /) &gt; E (+, -).</li>
      `;
    }
  }

  async function runParse() {
    renderActiveGrammar();
    try {
      const data = await postJson("/api/unit3", {
        mode: modeSel.value,
        expression: exprIn.value,
      });

      if (!data.valid) {
        renderStatusBanner(statusEl, false, "SYNTAX ERROR", data.error || "Invalid expression.");
        groupingPill.textContent = "Grouping: Invalid";
        treesBox.innerHTML = `<div class="diagram-canvas"><span class="field-hint">No parse tree produced for invalid input.</span></div>`;
        derivEl.innerHTML = `<li>Parsing halted on error.</li>`;
        return;
      }

      if (data.mode === "ambiguous") {
        renderStatusBanner(
          statusEl,
          !data.is_ambiguous ? null : false,
          data.is_ambiguous ? `AMBIGUOUS (${data.tree_count} TREES)` : "1 TREE FOUND",
          data.explanation
        );
        const trees = data.trees || [];
        groupingPill.textContent = trees.map((t) => `#${t.index}: ${t.grouping}`).join("  |  ");
        treesBox.innerHTML = `<div class="${trees.length > 1 ? "dual-grid" : ""}">
          ${trees
            .map(
              (t) => `
            <div>
              <h3 class="col-title" style="margin-bottom:6px;">Tree #${t.index} <span class="mono-pill">${escHtml(t.grouping)}</span></h3>
              <div class="diagram-canvas">${t.svg || ""}</div>
            </div>`
            )
            .join("")}
        </div>`;
        derivEl.innerHTML = trees
          .map((t) => `<li>Tree #${t.index} evaluation grouping: ${escHtml(t.grouping)}</li>`)
          .join("");
      } else {
        renderStatusBanner(statusEl, true, "UNIQUE PARSE TREE", data.explanation);
        groupingPill.textContent = `Grouping: ${data.grouping}`;
        treesBox.innerHTML = `<div class="diagram-canvas">${data.svg || ""}</div>`;
        derivEl.innerHTML = (data.rules_applied || [])
          .map((r, i) => `<li>${i + 1}. ${hlRule(r)}</li>`)
          .join("");
      }
    } catch (err) {
      renderStatusBanner(statusEl, false, "ERROR", err.message);
    }
  }

  runBtn.addEventListener("click", runParse);
  modeSel.addEventListener("change", runParse);
  document.querySelectorAll(".u3-preset").forEach((b) => {
    b.addEventListener("click", () => {
      exprIn.value = b.getAttribute("data-val") || "";
      runParse();
    });
  });

  runParse();
});
