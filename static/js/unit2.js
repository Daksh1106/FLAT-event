document.addEventListener("DOMContentLoaded", () => {
  initTabs("#unit2-tabs");

  // --- Tab 1: Pattern & RE Tester ---
  const tokIn = document.getElementById("u2-token-input");
  const reIn = document.getElementById("u2-re-input");
  const reTestIn = document.getElementById("u2-re-test");
  const patBtn = document.getElementById("u2-pat-run");
  const patStatus = document.getElementById("u2-pat-status");
  const patTbody = document.getElementById("u2-pat-tbody");
  const reStatus = document.getElementById("u2-re-status");
  const reSvg = document.getElementById("u2-re-svg");

  async function runPatterns() {
    try {
      const data = await postJson("/api/unit2", {
        action: "test_patterns",
        token: tokIn.value,
        regex: reIn.value,
        test_string: reTestIn.value,
      });
      const recognized = data.primary_classification !== "Unrecognized Token";
      renderStatusBanner(
        patStatus,
        recognized,
        recognized ? "CLASSIFIED" : "UNRECOGNIZED",
        `Primary token class: ${data.primary_classification}`
      );
      patTbody.innerHTML = (data.checks || [])
        .map(
          (c) => `
        <tr>
          <td><strong>${escHtml(c.name)}</strong></td>
          <td class="mono">${escHtml(c.pattern)}</td>
          <td class="mono">${c.matched ? "✓ Match" : "—"}</td>
        </tr>`
        )
        .join("");

      if (data.regex_ok) {
        renderStatusBanner(
          reStatus,
          data.regex_matched,
          data.regex_matched ? "NFA ACCEPT" : "NFA REJECT",
          `Compiled "${data.regex}" into ${data.nfa_states}-state Thompson ε-NFA; test string "${data.test_string || "ε"}" ${data.regex_matched ? "accepted" : "rejected"}.`
        );
        reSvg.innerHTML = data.dot ? data.svg || "" : "";
      } else {
        renderStatusBanner(reStatus, false, "RE ERROR", data.regex_error);
        reSvg.innerHTML = "";
      }
    } catch (err) {
      renderStatusBanner(patStatus, false, "ERROR", err.message);
    }
  }
  patBtn.addEventListener("click", runPatterns);
  document.querySelectorAll(".u2-tok-preset").forEach((b) => {
    b.addEventListener("click", () => {
      tokIn.value = b.getAttribute("data-val") || "";
      runPatterns();
    });
  });

  // --- Tab 2: Algebraic Laws ---
  const lawSel = document.getElementById("u2-law-select");
  const lawBtn = document.getElementById("u2-law-run");
  const lawStatus = document.getElementById("u2-law-status");
  const lawTbody = document.getElementById("u2-law-tbody");

  async function runLaw() {
    try {
      const data = await postJson("/api/unit2", { action: "algebraic_laws", law: lawSel.value });
      renderStatusBanner(
        lawStatus,
        data.equivalent_on_corpus,
        data.equivalent_on_corpus ? "IDENTITY VERIFIED" : "MISMATCH",
        `${data.title} (${data.lhs} ≡ ${data.rhs}): ${data.explanation} Tested ${data.tested_count} strings over {a, b}*.`
      );
      lawTbody.innerHTML = (data.samples || [])
        .map(
          (s) => `
        <tr>
          <td class="mono"><strong>${escHtml(s.string)}</strong></td>
          <td class="mono">${s.lhs_match ? "✓ In L(LHS)" : "∉"}</td>
          <td class="mono">${s.rhs_match ? "✓ In L(RHS)" : "∉"}</td>
          <td class="mono">${s.agree ? "✓ Equal" : "✕ Differs"}</td>
        </tr>`
        )
        .join("");
    } catch (err) {
      renderStatusBanner(lawStatus, false, "ERROR", err.message);
    }
  }
  lawBtn.addEventListener("click", runLaw);
  lawSel.addEventListener("change", runLaw);

  // --- Tab 3: DFA Minimization ---
  const minIn = document.getElementById("u2-min-input");
  const minBtn = document.getElementById("u2-min-run");
  const minStatus = document.getElementById("u2-min-status");
  const minOrigSvg = document.getElementById("u2-min-orig-svg");
  const minMinSvg = document.getElementById("u2-min-min-svg");
  const pairBody = document.getElementById("u2-pair-tbody");
  const eqBody = document.getElementById("u2-eq-tbody");

  async function runMin() {
    try {
      const data = await postJson("/api/unit2", { action: "minimize_dfa", input: minIn.value });
      if (!data.ok) {
        renderStatusBanner(minStatus, false, "INVALID INPUT", data.error);
        return;
      }
      renderStatusBanner(
        minStatus,
        true,
        `${data.original_states} → ${data.minimized_states} STATES`,
        `Table-filling reduced 5 states to 3 Myhill-Nerode equivalence classes. Input "${data.input}" -> Original: ${data.original_accepted ? "Accept" : "Reject"}, Minimized: ${data.minimized_accepted ? "Accept" : "Reject"}.`
      );
      minOrigSvg.innerHTML = data.original_svg || "";
      minMinSvg.innerHTML = data.minimized_svg || "";
      pairBody.innerHTML = (data.pair_table || [])
        .map(
          (p) => `
        <tr>
          <td class="mono">${escHtml(p.pair)}</td>
          <td class="mono">${p.distinguishable ? "Distinguishable" : "Equivalent"}</td>
          <td class="mono"><strong>${escHtml(p.witness)}</strong></td>
        </tr>`
        )
        .join("");
      eqBody.innerHTML = (data.equivalence_classes || [])
        .map(
          (c) => `
        <tr>
          <td class="mono"><strong>${escHtml(c.min_state)}</strong></td>
          <td class="mono">${escHtml(c.original_states)}</td>
          <td class="mono">${c.accepting ? "✓ Yes" : "No"}</td>
        </tr>`
        )
        .join("");
    } catch (err) {
      renderStatusBanner(minStatus, false, "ERROR", err.message);
    }
  }
  minBtn.addEventListener("click", runMin);

  // --- Tab 4: Non-Regular Pumping Lemma ---
  const nrP = document.getElementById("u2-nr-p");
  const nrX = document.getElementById("u2-nr-x");
  const nrY = document.getElementById("u2-nr-y");
  const nrI = document.getElementById("u2-nr-i");
  const nrBtn = document.getElementById("u2-nr-run");
  const nrStatus = document.getElementById("u2-nr-status");
  const nrDetails = document.getElementById("u2-nr-details");

  async function runNonReg() {
    try {
      const data = await postJson("/api/unit2", {
        action: "non_regular",
        p: Number(nrP.value),
        x_len: Number(nrX.value),
        y_len: Number(nrY.value),
        i: Number(nrI.value),
      });
      renderStatusBanner(
        nrStatus,
        !data.in_language,
        data.in_language ? "i = 1 (UNCHANGED)" : "CONTRADICTION FOUND",
        data.proof
      );
      nrDetails.innerHTML = `
        <ul class="rule-list">
          <li>Selected s = a^${data.p} b^${data.p} = ${escHtml(data.s)}</li>
          <li>Split xyz (|xy| ≤ p): x = "${escHtml(data.x)}", y = "${escHtml(data.y)}", z = "${escHtml(data.z)}"</li>
          <li>Pumped xy^${data.i}z = "${escHtml(data.pumped)}" → #a = ${data.a_count}, #b = ${data.b_count}</li>
        </ul>
      `;
    } catch (err) {
      renderStatusBanner(nrStatus, false, "ERROR", err.message);
    }
  }
  nrBtn.addEventListener("click", runNonReg);

  runPatterns();
  runLaw();
  runMin();
  runNonReg();
});
