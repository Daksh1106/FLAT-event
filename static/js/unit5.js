document.addEventListener("DOMContentLoaded", () => {
  initTabs("#unit5-tabs");

  function renderNormalForm(prefix, data, statusEl, beforeEl, afterEl, stepsEl) {
    if (!data.ok) {
      renderStatusBanner(statusEl, false, "CONVERSION ERROR", `${data.error} ${data.limitation_note || ""}`);
      beforeEl.innerHTML = "";
      afterEl.innerHTML = "";
      stepsEl.innerHTML = "";
      return;
    }
    const label = prefix.toUpperCase();
    renderStatusBanner(
      statusEl,
      data.verified,
      data.verified ? `VERIFIED ${label}` : `${label} CHECK FAILED`,
      `${data.verified ? `Every production satisfies ${label} constraints.` : "Result did not pass structural verification."} ${data.limitation_note || ""}`
    );
    beforeEl.innerHTML = (data.before || []).map((r) => `<li>${escHtml(r)}</li>`).join("");
    afterEl.innerHTML = (data.after || []).map((r) => `<li>${escHtml(r)}</li>`).join("");
    stepsEl.innerHTML = (data.steps || [])
      .map(
        (st) => `
      <div class="pane" style="background:var(--bg-well);">
        <div class="pane-header" style="padding:0.45rem 0.75rem;">
          <span class="pane-title">${escHtml(st.title)}</span>
        </div>
        <div class="pane-body" style="padding:0.65rem 0.75rem; gap:0.45rem;">
          <div class="field-hint">${escHtml(st.detail)}</div>
          <ul class="rule-list" style="border:0; padding:0;">${(st.rules || []).map((r) => `<li>${escHtml(r)}</li>`).join("")}</ul>
        </div>
      </div>`
      )
      .join("");
  }

  // --- Tab 1: CNF ---
  const cnfIn = document.getElementById("cnf-input");
  const cnfBtn = document.getElementById("cnf-run-btn");
  const cnfStatus = document.getElementById("cnf-status");
  const cnfBefore = document.getElementById("cnf-before");
  const cnfAfter = document.getElementById("cnf-after");
  const cnfSteps = document.getElementById("cnf-steps");

  async function runCnf() {
    try {
      const data = await postJson("/api/unit5", { action: "to_cnf", grammar: cnfIn.value });
      renderNormalForm("cnf", data, cnfStatus, cnfBefore, cnfAfter, cnfSteps);
    } catch (err) {
      renderStatusBanner(cnfStatus, false, "ERROR", err.message);
    }
  }
  cnfBtn.addEventListener("click", runCnf);
  document.querySelectorAll(".u5-cnf-preset").forEach((b) => {
    b.addEventListener("click", () => {
      cnfIn.value = b.getAttribute("data-val") || "";
      runCnf();
    });
  });

  // --- Tab 2: GNF ---
  const gnfIn = document.getElementById("gnf-input");
  const gnfBtn = document.getElementById("gnf-run-btn");
  const gnfStatus = document.getElementById("gnf-status");
  const gnfBefore = document.getElementById("gnf-before");
  const gnfAfter = document.getElementById("gnf-after");
  const gnfSteps = document.getElementById("gnf-steps");

  async function runGnf() {
    try {
      const data = await postJson("/api/unit5", { action: "to_gnf", grammar: gnfIn.value });
      renderNormalForm("gnf", data, gnfStatus, gnfBefore, gnfAfter, gnfSteps);
    } catch (err) {
      renderStatusBanner(gnfStatus, false, "ERROR", err.message);
    }
  }
  gnfBtn.addEventListener("click", runGnf);
  document.querySelectorAll(".u5-gnf-preset").forEach((b) => {
    b.addEventListener("click", () => {
      gnfIn.value = b.getAttribute("data-val") || "";
      runGnf();
    });
  });

  // --- Tab 3: CFL Pumping Lemma ---
  const u5P = document.getElementById("u5-p");
  const u5Start = document.getElementById("u5-start");
  const u5V = document.getElementById("u5-v");
  const u5X = document.getElementById("u5-x");
  const u5Y = document.getElementById("u5-y");
  const u5I = document.getElementById("u5-i");
  const u5PumpBtn = document.getElementById("u5-pump-btn");
  const u5PumpStatus = document.getElementById("u5-pump-status");
  const u5PumpDetails = document.getElementById("u5-pump-details");

  async function runCflPump() {
    try {
      const data = await postJson("/api/unit5", {
        action: "pumping_cfl",
        p: Number(u5P.value),
        vxy_start: Number(u5Start.value),
        v_len: Number(u5V.value),
        x_len: Number(u5X.value),
        y_len: Number(u5Y.value),
        i: Number(u5I.value),
      });
      if (!data.ok) {
        renderStatusBanner(u5PumpStatus, false, "INVALID SPLIT", data.error);
        u5PumpDetails.innerHTML = "";
        return;
      }
      renderStatusBanner(
        u5PumpStatus,
        !data.in_language,
        data.in_language ? "i = 1 (UNCHANGED)" : "CONTRADICTION VERIFIED",
        data.proof
      );
      u5PumpDetails.innerHTML = `
        <ul class="rule-list">
          <li>Target s = a^${data.p} b^${data.p} c^${data.p} = ${escHtml(data.s)}</li>
          <li>Split uvxyz (|vxy| ≤ ${data.p}, |vy| ≥ 1): u="${escHtml(data.u)}", v="${escHtml(data.v)}", x="${escHtml(data.x)}", y="${escHtml(data.y)}", z="${escHtml(data.z)}"</li>
          <li>Pumped uv^${data.i}xy^${data.i}z = "${escHtml(data.pumped)}" → #a=${data.counts.a}, #b=${data.counts.b}, #c=${data.counts.c}</li>
        </ul>
      `;
    } catch (err) {
      renderStatusBanner(u5PumpStatus, false, "ERROR", err.message);
    }
  }
  u5PumpBtn.addEventListener("click", runCflPump);

  runCnf();
  runGnf();
  runCflPump();
});
