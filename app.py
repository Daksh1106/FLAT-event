from typing import Any, Dict, Tuple

from flask import Flask, jsonify, render_template, request

from engine import ENGINE_PATH, EngineError, run_engine
from graphviz_helper import find_dot_binary, render_dot_svg

app = Flask(__name__)


def _attach_svgs(result: Dict[str, Any]) -> Dict[str, Any]:
    """Render any Graphviz DOT fields in the C++ result dictionary into inline SVG."""
    dot_keys = [
        ("dot", "svg"),
        ("enfa_dot", "enfa_svg"),
        ("dfa_dot", "dfa_svg"),
        ("original_dot", "original_svg"),
        ("minimized_dot", "minimized_svg"),
    ]
    for dot_key, svg_key in dot_keys:
        if isinstance(result.get(dot_key), str):
            result[svg_key] = render_dot_svg(result[dot_key])

    trees = result.get("trees")
    if isinstance(trees, list):
        for tree in trees:
            if isinstance(tree, dict) and isinstance(tree.get("dot"), str):
                tree["svg"] = render_dot_svg(tree["dot"])

    return result


def _parse_json_body() -> Tuple[Dict[str, Any], Any]:
    data = request.get_json(silent=True)
    if not isinstance(data, dict):
        return {}, (jsonify({"ok": False, "error": "Request body must be a JSON object."}), 400)
    return data, None


def _dispatch_module(module_name: str, payload: Dict[str, Any]):
    req_obj = dict(payload)
    req_obj["module"] = module_name
    try:
        res = run_engine(req_obj)
    except EngineError as exc:
        return jsonify({"ok": False, "error": str(exc)}), 500
    _attach_svgs(res)
    return jsonify(res)


# --- Page Routes ---
@app.route("/")
def index():
    return render_template("index.html", active_page="index")


@app.route("/validator")
def validator_page():
    return render_template("validator.html", active_page="validator")


@app.route("/unit1")
def unit1_page():
    return render_template("unit1.html", active_page="unit1")


@app.route("/unit2")
def unit2_page():
    return render_template("unit2.html", active_page="unit2")


@app.route("/unit3")
def unit3_page():
    return render_template("unit3.html", active_page="unit3")


@app.route("/unit4")
def unit4_page():
    return render_template("unit4.html", active_page="unit4")


@app.route("/unit5")
def unit5_page():
    return render_template("unit5.html", active_page="unit5")


# --- API Routes ---
@app.route("/api/health")
def api_health():
    return jsonify(
        {
            "ok": True,
            "cpp_engine_built": ENGINE_PATH.exists(),
            "graphviz_available": find_dot_binary() is not None,
        }
    )


@app.route("/api/validator", methods=["POST"])
def api_validator():
    data, err = _parse_json_body()
    if err:
        return err
    return _dispatch_module("validator", data)


@app.route("/api/unit1", methods=["POST"])
def api_unit1():
    data, err = _parse_json_body()
    if err:
        return err
    return _dispatch_module("automata", data)


@app.route("/api/unit2", methods=["POST"])
def api_unit2():
    data, err = _parse_json_body()
    if err:
        return err
    return _dispatch_module("regex", data)


@app.route("/api/unit3", methods=["POST"])
def api_unit3():
    data, err = _parse_json_body()
    if err:
        return err
    return _dispatch_module("grammar", data)


@app.route("/api/unit4", methods=["POST"])
def api_unit4():
    data, err = _parse_json_body()
    if err:
        return err
    sim = data.get("simulator", "pda")
    if sim == "turing":
        return _dispatch_module("turing", data)
    return _dispatch_module("pda", data)


@app.route("/api/unit5", methods=["POST"])
def api_unit5():
    data, err = _parse_json_body()
    if err:
        return err
    return _dispatch_module("normal_forms", data)


if __name__ == "__main__":
    app.run(host="127.0.0.1", port=5050, debug=False)
