import pytest

from app import app


@pytest.fixture
def client():
    app.config["TESTING"] = True
    with app.test_client() as c:
        yield c


def test_health_and_pages(client):
    res = client.get("/api/health")
    assert res.status_code == 200
    data = res.get_json()
    assert data["ok"] is True
    assert data["cpp_engine_built"] is True
    assert data["graphviz_available"] is True

    for route in ["/", "/validator", "/unit1", "/unit2", "/unit3", "/unit4", "/unit5"]:
        page = client.get(route)
        assert page.status_code == 200


@pytest.mark.parametrize(
    "code",
    [
        "int age = 20;",
        "float price = 25.5;",
        "char grade = 'A';",
        "int sum = a + b;",
        "age = 25;",
        "int res = (a + b) * 2;",
    ],
)
def test_validator_valid_statements(client, code):
    res = client.post("/api/validator", json={"code": code})
    assert res.status_code == 200
    data = res.get_json()
    assert data["ok"] is True
    assert data["valid"] is True
    assert len(data["errors"]) == 0
    assert "<svg" in (data.get("svg") or "")


@pytest.mark.parametrize(
    "code",
    [
        "int age = 20",
        "int 9age = 20;",
        "int = 20;",
        "int sum = a + * b;",
        "int sum = (a + b;",
        "char g = 'AB';",
    ],
)
def test_validator_invalid_statements(client, code):
    res = client.post("/api/validator", json={"code": code})
    assert res.status_code == 200
    data = res.get_json()
    assert data["ok"] is True
    assert data["valid"] is False
    assert len(data["errors"]) >= 1


def test_unit1_automata(client):
    # DFA Identifier
    r1 = client.post("/api/unit1", json={"action": "dfa_identifier", "input": "count_1"}).get_json()
    assert r1["accepted"] is True and r1["final_state"] == "q1" and "<svg" in r1["svg"]

    r2 = client.post("/api/unit1", json={"action": "dfa_identifier", "input": "9lives"}).get_json()
    assert r2["accepted"] is False and r2["final_state"] == "q_dead"

    # NFA ends in ab
    r3 = client.post("/api/unit1", json={"action": "nfa_ends_ab", "input": "aaab"}).get_json()
    assert r3["accepted"] is True

    r4 = client.post("/api/unit1", json={"action": "nfa_ends_ab", "input": "aba"}).get_json()
    assert r4["accepted"] is False

    # ε-NFA -> DFA conversion
    r5 = client.post(
        "/api/unit1", json={"action": "enfa_to_dfa", "preset": "a_star_b_plus", "input": "aab"}
    ).get_json()
    assert r5["accepted"] is True and r5["dfa_accepted"] is True
    assert "<svg" in r5["enfa_svg"] and "<svg" in r5["dfa_svg"]
    assert len(r5["conversion_table"]) >= 3


def test_unit2_regex_and_minimization(client):
    r1 = client.post(
        "/api/unit2",
        json={"action": "test_patterns", "token": "25.5", "regex": "(a|b)*abb", "test_string": "aabb"},
    ).get_json()
    assert r1["primary_classification"] == "Decimal Constant"
    assert r1["regex_matched"] is True and "<svg" in r1["svg"]

    r2 = client.post("/api/unit2", json={"action": "algebraic_laws", "law": "sum_star"}).get_json()
    assert r2["equivalent_on_corpus"] is True

    r3 = client.post("/api/unit2", json={"action": "minimize_dfa", "input": "ba"}).get_json()
    assert r3["original_states"] == 5 and r3["minimized_states"] == 3
    assert r3["original_accepted"] is True and r3["minimized_accepted"] is True
    assert "<svg" in r3["original_svg"] and "<svg" in r3["minimized_svg"]

    r4 = client.post(
        "/api/unit2", json={"action": "non_regular", "p": 3, "x_len": 1, "y_len": 2, "i": 2}
    ).get_json()
    assert r4["in_language"] is False


def test_unit3_cfg_and_ambiguity(client):
    r1 = client.post("/api/unit3", json={"mode": "unambiguous", "expression": "a + b * c"}).get_json()
    assert r1["valid"] is True and r1["is_ambiguous"] is False
    assert r1["grouping"] == "(a + (b * c))"
    assert "<svg" in r1["svg"]

    r2 = client.post("/api/unit3", json={"mode": "ambiguous", "expression": "a + b * c"}).get_json()
    assert r2["valid"] is True and r2["is_ambiguous"] is True
    assert r2["tree_count"] == 2
    assert "<svg" in r2["trees"][0]["svg"] and "<svg" in r2["trees"][1]["svg"]

    r3 = client.post("/api/unit3", json={"mode": "unambiguous", "expression": "a + * b"}).get_json()
    assert r3["valid"] is False


def test_unit4_pda_and_turing(client):
    r1 = client.post(
        "/api/unit4", json={"simulator": "pda", "mode": "balanced_parens", "input": "({[]})"}
    ).get_json()
    assert r1["accepted"] is True and "<svg" in r1["svg"]

    r2 = client.post(
        "/api/unit4", json={"simulator": "pda", "mode": "balanced_parens", "input": "([)]"}
    ).get_json()
    assert r2["accepted"] is False

    r3 = client.post(
        "/api/unit4", json={"simulator": "pda", "mode": "dpda_anbn", "input": "aaabbb"}
    ).get_json()
    assert r3["accepted"] is True

    r3_bad = client.post(
        "/api/unit4", json={"simulator": "pda", "mode": "dpda_anbn", "input": "aba"}
    ).get_json()
    assert r3_bad["accepted"] is False

    r4 = client.post("/api/unit4", json={"simulator": "turing", "input": "111011"}).get_json()
    assert r4["accepted"] is True and r4["result_decimal"] == 5 and "<svg" in r4["svg"]

    r4_bad = client.post("/api/unit4", json={"simulator": "turing", "input": "111"}).get_json()
    assert r4_bad["accepted"] is False


def test_unit5_normal_forms(client):
    r1 = client.post(
        "/api/unit5", json={"action": "to_cnf", "grammar": "S -> ASA | aB\nA -> B | S\nB -> b | eps"}
    ).get_json()
    assert r1["ok"] is True and r1["verified"] is True

    r1_expr = client.post(
        "/api/unit5", json={"action": "to_cnf", "grammar": "E -> E+T | T\nT -> T*F | F\nF -> a"}
    ).get_json()
    assert r1_expr["ok"] is True and r1_expr["verified"] is True

    r2 = client.post(
        "/api/unit5", json={"action": "to_gnf", "grammar": "S -> AB | a\nA -> BS | b\nB -> SA | a"}
    ).get_json()
    assert r2["ok"] is True and r2["verified"] is True

    r2_expr = client.post(
        "/api/unit5", json={"action": "to_gnf", "grammar": "E -> E+T | T\nT -> T*F | F\nF -> a"}
    ).get_json()
    assert r2_expr["ok"] is True and r2_expr["verified"] is True

    r3 = client.post(
        "/api/unit5",
        json={"action": "pumping_cfl", "p": 3, "vxy_start": 1, "v_len": 1, "x_len": 1, "y_len": 1, "i": 2},
    ).get_json()
    assert r3["ok"] is True and r3["in_language"] is False
