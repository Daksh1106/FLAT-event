"""Frontend shell checks: every page renders the workspace chrome, navigation targets exist,
and the element IDs the page scripts rely on are present in the templates."""
import re
from pathlib import Path

import pytest

from app import app

ROOT = Path(__file__).resolve().parent.parent
PAGES = ["/", "/validator", "/unit1", "/unit2", "/unit3", "/unit4", "/unit5"]
SHELL_MARKERS = [
    'class="activitybar"',
    'id="sidebar"',
    'id="editor-tabs"',
    'id="breadcrumbs"',
    'id="panel"',
    'id="sb-health"',
    'src="/static/js/workspace.js"',
]


@pytest.fixture
def client():
    app.config["TESTING"] = True
    with app.test_client() as c:
        yield c


@pytest.mark.parametrize("route", PAGES)
def test_pages_render_workspace_shell(client, route):
    html = client.get(route).get_data(as_text=True)
    for marker in SHELL_MARKERS:
        assert marker in html, f"{route} is missing {marker}"
    assert html.count('aria-current="page"') >= 1


def test_explorer_links_resolve(client):
    html = client.get("/").get_data(as_text=True)
    hrefs = set(re.findall(r'class="tree-link[^"]*" href="([^"#]+)', html))
    assert {"/", "/validator", "/unit1", "/unit2", "/unit3", "/unit4", "/unit5"} <= hrefs
    for href in hrefs:
        assert client.get(href).status_code == 200


def test_tool_deep_links_match_tab_ids(client):
    for route in ["/unit1", "/unit2", "/unit4", "/unit5"]:
        html = client.get(route).get_data(as_text=True)
        linked = set(re.findall(r'class="tree-link tool-link" href="' + route + r'#([\w-]+)"', html))
        tabs = set(re.findall(r'role="tab" id="([\w-]+)"', html))
        assert linked and linked <= tabs, f"{route}: {linked - tabs}"


@pytest.mark.parametrize("name", ["index", "validator", "unit1", "unit2", "unit3", "unit4", "unit5"])
def test_script_element_ids_exist_in_templates(name):
    js_path = ROOT / "static" / "js" / f"{'validator' if name == 'validator' else name}.js"
    template = (ROOT / "templates" / f"{name}.html").read_text(encoding="utf-8")
    source = js_path.read_text(encoding="utf-8") if js_path.exists() else template
    ids = set(re.findall(r'getElementById\("([\w-]+)"\)', source))
    if name == "index":
        ids |= set(re.findall(r'getElementById\("([\w-]+)"\)', template))
    missing = [i for i in ids if f'id="{i}"' not in template]
    assert not missing, f"{name}: ids used by script but absent from template: {missing}"


def test_static_assets_served(client):
    for path in ["/static/css/styles.css", "/static/js/common.js", "/static/js/editor.js", "/static/js/workspace.js"]:
        assert client.get(path).status_code == 200
