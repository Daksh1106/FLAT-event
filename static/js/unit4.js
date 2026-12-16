document.addEventListener("DOMContentLoaded", () => {
  initTabs("#unit4-tabs");

  // --- Tab 1: PDA Balanced Parentheses ---
  const pdaIn = document.getElementById("pda-input");
  const pdaRunBtn = document.getElementById("pda-run-btn");
  const pdaPrevBtn = document.getElementById("pda-prev-btn");
  const pdaNextBtn = document.getElementById("pda-next-btn");
  const pdaStatus = document.getElementById("pda-status");
  const pdaStackBox = document.getElementById("pda-stack-box");
  const pdaStepLbl = document.getElementById("pda-step-lbl");
  const pdaSvg = document.getElementById("pda-svg");
  const pdaTbody = document.getElementById("pda-id-tbody");

  let pdaSteps = [];
  let pdaIdx = 0;

  function renderPdaStep() {
    if (!pdaSteps.length) return;
    const s = pdaSteps[pdaIdx];
    pdaStepLbl.textContent = `Step ${s.step} (${s.state})`;
    const frames = s.stack || ["$"];
    pdaStackBox.innerHTML = frames
      .map(
        (item, idx) =>
          `<div class="stack-frame ${idx === frames.length - 1 ? "is-top" : ""}">${escHtml(item)}</div>`
      )
      .join("");
    pdaTbody.innerHTML = pdaSteps
      .map(
        (r, i) => `
      <tr class="${i === pdaIdx ? "is-active" : ""}">
        <td class="mono">${r.step}</td>
        <td class="mono"><strong>${escHtml(r.input_char)}</strong></td>
        <td class="mono">${escHtml(r.action)}</td>
        <td class="mono">${escHtml(r.id)}</td>
      </tr>`
      )
      .join("");
  }

  async function runPda(jumpToEnd = true) {
    try {
      const data = await postJson("/api/unit4", {
        simulator: "pda",
        mode: "balanced_parens",
        input: pdaIn.value,
      });
      renderStatusBanner(
        pdaStatus,
        data.accepted,
        data.accepted ? "ACCEPTED" : "REJECTED",
        data.reason
      );
      pdaSvg.innerHTML = data.svg || "";
      pdaSteps = data.steps || [];
      pdaIdx = jumpToEnd && pdaSteps.length ? pdaSteps.length - 1 : 0;
      renderPdaStep();
    } catch (err) {
      renderStatusBanner(pdaStatus, false, "ERROR", err.message);
    }
  }
  pdaRunBtn.addEventListener("click", () => runPda(true));
  pdaPrevBtn.addEventListener("click", () => {
    if (pdaIdx > 0) {
      pdaIdx -= 1;
      renderPdaStep();
    }
  });
  pdaNextBtn.addEventListener("click", () => {
    if (pdaIdx + 1 < pdaSteps.length) {
      pdaIdx += 1;
      renderPdaStep();
    }
  });

  // --- Tab 2: DPDA a^n b^n ---
  const dpdaIn = document.getElementById("dpda-input");
  const dpdaBtn = document.getElementById("dpda-run-btn");
  const dpdaStatus = document.getElementById("dpda-status");
  const dpdaSvg = document.getElementById("dpda-svg");
  const dpdaBody = document.getElementById("dpda-id-tbody");

  async function runDpda() {
    try {
      const data = await postJson("/api/unit4", {
        simulator: "pda",
        mode: "dpda_anbn",
        input: dpdaIn.value,
      });
      renderStatusBanner(
        dpdaStatus,
        data.accepted,
        data.accepted ? "ACCEPTED" : "REJECTED",
        data.reason
      );
      dpdaSvg.innerHTML = data.svg || "";
      dpdaBody.innerHTML = (data.steps || [])
        .map(
          (r) => `
        <tr>
          <td class="mono">${r.step}</td>
          <td class="mono"><strong>${escHtml(r.input_char)}</strong></td>
          <td class="mono">${escHtml(r.action)}</td>
          <td class="mono">${escHtml(r.id)}</td>
        </tr>`
        )
        .join("");
    } catch (err) {
      renderStatusBanner(dpdaStatus, false, "ERROR", err.message);
    }
  }
  dpdaBtn.addEventListener("click", runDpda);

  // --- Tab 3: Turing Machine ---
  const tmIn = document.getElementById("tm-input");
  const tmRunBtn = document.getElementById("tm-run-btn");
  const tmPrevBtn = document.getElementById("tm-prev-btn");
  const tmNextBtn = document.getElementById("tm-next-btn");
  const tmResetBtn = document.getElementById("tm-reset-btn");
  const tmStatus = document.getElementById("tm-status");
  const tmTape = document.getElementById("tm-tape-strip");
  const tmStepMeta = document.getElementById("tm-step-meta");
  const tmSvg = document.getElementById("tm-svg");
  const tmBody = document.getElementById("tm-trace-tbody");

  let tmSteps = [];
  let tmIdx = 0;

  function renderTmStep() {
    if (!tmSteps.length) return;
    const s = tmSteps[tmIdx];
    tmStepMeta.textContent = `Step ${s.step} • State: ${s.state} • ${s.rule}`;
    tmTape.innerHTML = (s.tape || [])
      .map(
        (cell, i) =>
          `<div class="tm-cell ${i === s.head ? "is-head" : ""}">${escHtml(cell)}</div>`
      )
      .join("");
    tmBody.innerHTML = tmSteps
      .map(
        (r, i) => `
      <tr class="${i === tmIdx ? "is-active" : ""}">
        <td class="mono">${r.step}</td>
        <td class="mono">${escHtml(r.state)}</td>
        <td class="mono">${escHtml(r.rule)}</td>
        <td class="mono">${escHtml(r.tape_str)}</td>
      </tr>`
      )
      .join("");
  }

  async function runTm(jumpToEnd = true) {
    try {
      const data = await postJson("/api/unit4", { simulator: "turing", input: tmIn.value });
      if (!data.ok) {
        renderStatusBanner(tmStatus, false, "INVALID INPUT", data.error);
        return;
      }
      const msg = data.accepted
        ? `Halted in ${data.final_state}: ${data.operand_1} + ${data.operand_2} = ${data.result_decimal} (tape: ${data.result_unary}).`
        : `Halted in ${data.final_state}: malformed unary addition input.`;
      renderStatusBanner(tmStatus, data.accepted, data.accepted ? "HALT & ACCEPT" : "REJECT", msg);
      tmSvg.innerHTML = data.svg || "";
      tmSteps = data.steps || [];
      tmIdx = jumpToEnd && tmSteps.length ? tmSteps.length - 1 : 0;
      renderTmStep();
    } catch (err) {
      renderStatusBanner(tmStatus, false, "ERROR", err.message);
    }
  }
  tmRunBtn.addEventListener("click", () => runTm(true));
  tmResetBtn.addEventListener("click", () => {
    tmIdx = 0;
    renderTmStep();
  });
  tmPrevBtn.addEventListener("click", () => {
    if (tmIdx > 0) {
      tmIdx -= 1;
      renderTmStep();
    }
  });
  tmNextBtn.addEventListener("click", () => {
    if (tmIdx + 1 < tmSteps.length) {
      tmIdx += 1;
      renderTmStep();
    }
  });

  document.querySelectorAll(".u4-preset").forEach((b) => {
    b.addEventListener("click", () => {
      const mode = b.getAttribute("data-mode");
      const val = b.getAttribute("data-val") || "";
      if (mode === "pda") {
        pdaIn.value = val;
        runPda(true);
      } else if (mode === "dpda") {
        dpdaIn.value = val;
        runDpda();
      } else if (mode === "tm") {
        tmIn.value = val;
        runTm(true);
      }
    });
  });

  runPda(true);
  runDpda();
  runTm(true);
});
