document.addEventListener("DOMContentLoaded", () => {
  initTabs("#unit1-tabs");

  // --- Tab 1: DFA Identifier ---
  const dfaInput = document.getElementById("dfa-input");
  const dfaRun = document.getElementById("dfa-run-btn");
  const dfaStepBtn = document.getElementById("dfa-step-btn");
  const dfaResetBtn = document.getElementById("dfa-reset-btn");
  const dfaStatus = document.getElementById("dfa-status");
  const dfaTraceBody = document.getElementById("dfa-trace-tbody");
  const dfaTableBody = document.getElementById("dfa-table-tbody");
  const dfaSvg = document.getElementById("dfa-svg");

  let dfaLastData = null;
  let dfaStepIdx = -1;

  function renderDfaTrace() {
    if (!dfaLastData) return;
    const rows = dfaLastData.trace || [];
    if (rows.length === 0) {
      dfaTraceBody.innerHTML = `<tr><td colspan="5">Empty string (0 steps). Remains in start state q0.</td></tr>`;
      return;
    }
    const limit = dfaStepIdx === -1 ? rows.length : dfaStepIdx;
    dfaTraceBody.innerHTML = rows
      .slice(0, limit)
      .map(
        (r, i) => `
      <tr class="${dfaStepIdx !== -1 && i === limit - 1 ? "is-active" : ""}">
        <td class="mono">${r.step}</td>
        <td class="mono"><strong>${escHtml(r.char)}</strong></td>
        <td class="mono">${escHtml(r.char_class)}</td>
        <td class="mono">${escHtml(r.from)}</td>
        <td class="mono">${escHtml(r.to)}</td>
      </tr>`
      )
      .join("");
  }

  async function runDfa(stepMode = false) {
    try {
      const data = await postJson("/api/unit1", { action: "dfa_identifier", input: dfaInput.value });
      if (!data.ok) {
        renderStatusBanner(dfaStatus, false, "ERROR", data.error);
        return;
      }
      dfaLastData = data;
      dfaStepIdx = stepMode ? Math.min(1, (data.trace || []).length) : -1;
      renderStatusBanner(
        dfaStatus,
        data.accepted,
        data.accepted ? "ACCEPTED" : "REJECTED",
        `${data.reason} Final state: ${data.final_state}.`
      );
      dfaSvg.innerHTML = data.svg || "";
      dfaTableBody.innerHTML = (data.transition_table || [])
        .map(
          (row) => `
        <tr>
          <td class="mono"><strong>${escHtml(row.state)}</strong></td>
          <td class="mono">${escHtml(row.letter_underscore)}</td>
          <td class="mono">${escHtml(row.digit)}</td>
          <td class="mono">${escHtml(row.other)}</td>
        </tr>`
        )
        .join("");
      renderDfaTrace();
    } catch (err) {
      renderStatusBanner(dfaStatus, false, "ERROR", err.message);
    }
  }

  dfaRun.addEventListener("click", () => runDfa(false));
  dfaStepBtn.addEventListener("click", () => {
    if (!dfaLastData || dfaLastData.input !== dfaInput.value) {
      runDfa(true);
    } else {
      const total = (dfaLastData.trace || []).length;
      if (dfaStepIdx === -1) dfaStepIdx = 1;
      else if (dfaStepIdx < total) dfaStepIdx += 1;
      renderDfaTrace();
    }
  });
  dfaResetBtn.addEventListener("click", () => {
    dfaStepIdx = 0;
    renderDfaTrace();
  });

  // --- Tab 2: NFA ---
  const nfaInput = document.getElementById("nfa-input");
  const nfaRun = document.getElementById("nfa-run-btn");
  const nfaStatus = document.getElementById("nfa-status");
  const nfaBody = document.getElementById("nfa-trace-tbody");
  const nfaSvg = document.getElementById("nfa-svg");

  async function runNfa() {
    try {
      const data = await postJson("/api/unit1", { action: "nfa_ends_ab", input: nfaInput.value });
      if (!data.ok) {
        renderStatusBanner(nfaStatus, false, "INVALID INPUT", data.error);
        nfaBody.innerHTML = "";
        return;
      }
      renderStatusBanner(
        nfaStatus,
        data.accepted,
        data.accepted ? "ACCEPTED" : "REJECTED",
        `${data.reason} Final active set: ${data.final_states}.`
      );
      nfaSvg.innerHTML = data.svg || "";
      nfaBody.innerHTML = (data.trace || [])
        .map(
          (r) => `
        <tr>
          <td class="mono">${r.step}</td>
          <td class="mono"><strong>${escHtml(r.char)}</strong></td>
          <td class="mono">${escHtml(r.active_states)}</td>
          <td>${escHtml(r.detail)}</td>
        </tr>`
        )
        .join("");
    } catch (err) {
      renderStatusBanner(nfaStatus, false, "ERROR", err.message);
    }
  }
  nfaRun.addEventListener("click", runNfa);

  // --- Tab 3: ε-NFA ---
  const enfaPreset = document.getElementById("enfa-preset");
  const enfaInput = document.getElementById("enfa-input");
  const enfaRun = document.getElementById("enfa-run-btn");
  const enfaStatus = document.getElementById("enfa-status");
  const enfaBody = document.getElementById("enfa-trace-tbody");
  const enfaSvg = document.getElementById("enfa-svg");

  enfaPreset.addEventListener("change", () => {
    enfaInput.value = enfaPreset.value === "signed_digits" ? "+42".replace("42", "dd") : "aab";
    runEnfa();
  });

  async function runEnfa() {
    try {
      const data = await postJson("/api/unit1", {
        action: "enfa_demo",
        preset: enfaPreset.value,
        input: enfaInput.value,
      });
      if (!data.ok) {
        renderStatusBanner(enfaStatus, false, "INVALID INPUT", data.error);
        enfaBody.innerHTML = "";
        return;
      }
      renderStatusBanner(
        enfaStatus,
        data.accepted,
        data.accepted ? "ACCEPTED" : "REJECTED",
        `${data.reason}`
      );
      enfaSvg.innerHTML = data.enfa_svg || "";
      enfaBody.innerHTML = (data.trace || [])
        .map(
          (r) => `
        <tr>
          <td class="mono">${r.step}</td>
          <td class="mono"><strong>${escHtml(r.char)}</strong></td>
          <td class="mono">${escHtml(r.active_states)}</td>
          <td class="mono">${escHtml(r.detail)}</td>
        </tr>`
        )
        .join("");
    } catch (err) {
      renderStatusBanner(enfaStatus, false, "ERROR", err.message);
    }
  }
  enfaRun.addEventListener("click", runEnfa);

  // --- Tab 4: ε-NFA -> DFA Conversion ---
  const convPreset = document.getElementById("conv-preset");
  const convInput = document.getElementById("conv-input");
  const convRun = document.getElementById("conv-run-btn");
  const convStatus = document.getElementById("conv-status");
  const convEnfaSvg = document.getElementById("conv-enfa-svg");
  const convDfaSvg = document.getElementById("conv-dfa-svg");
  const convThead = document.getElementById("conv-thead");
  const convTbody = document.getElementById("conv-tbody");

  convPreset.addEventListener("change", () => {
    convInput.value = convPreset.value === "signed_digits" ? "+dd" : "aab";
    runConversion();
  });

  async function runConversion() {
    try {
      const data = await postJson("/api/unit1", {
        action: "enfa_to_dfa",
        preset: convPreset.value,
        input: convInput.value,
      });
      if (!data.ok) {
        renderStatusBanner(convStatus, false, "INVALID INPUT", data.error);
        return;
      }
      renderStatusBanner(
        convStatus,
        data.dfa_accepted,
        data.dfa_accepted ? "EQUIVALENT ACCEPT" : "EQUIVALENT REJECT",
        data.reason
      );
      convEnfaSvg.innerHTML = data.enfa_svg || "";
      convDfaSvg.innerHTML = data.dfa_svg || "";

      const rows = data.conversion_table || [];
      if (rows.length > 0) {
        const syms = Object.keys(rows[0].transitions || {});
        convThead.innerHTML = `<tr>
          <th scope="col">DFA State</th>
          <th scope="col">ε-NFA Subset</th>
          ${syms.map((s) => `<th scope="col">δ(·, '${escHtml(s)}')</th>`).join("")}
          <th scope="col">Accepting</th>
        </tr>`;
        convTbody.innerHTML = rows
          .map(
            (r) => `<tr>
            <td class="mono"><strong>${escHtml(r.dfa_state)}</strong></td>
            <td class="mono">${escHtml(r.nfa_subset)}</td>
            ${syms.map((s) => `<td class="mono">${escHtml(r.transitions[s])}</td>`).join("")}
            <td class="mono">${r.accepting ? "✓ Yes" : "No"}</td>
          </tr>`
          )
          .join("");
      }
    } catch (err) {
      renderStatusBanner(convStatus, false, "ERROR", err.message);
    }
  }
  convRun.addEventListener("click", runConversion);

  document.querySelectorAll(".u1-preset").forEach((btn) => {
    btn.addEventListener("click", () => {
      const target = btn.getAttribute("data-target");
      const val = btn.getAttribute("data-val") || "";
      if (target === "dfa") {
        dfaInput.value = val;
        runDfa(false);
      } else if (target === "nfa") {
        nfaInput.value = val;
        runNfa();
      }
    });
  });

  // Initial runs
  runDfa(false);
  runNfa();
  runEnfa();
  runConversion();
});
