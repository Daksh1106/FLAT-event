import json
import os
import subprocess
from pathlib import Path
from typing import Any, Dict

BASE_DIR = Path(__file__).resolve().parent
ENGINE_PATH = BASE_DIR / "build" / ("flat_engine.exe" if os.name == "nt" else "flat_engine")


class EngineError(RuntimeError):
    """Raised when the C++ FLAT engine cannot be executed or returns invalid output."""


def run_engine(payload: Dict[str, Any], timeout: float = 5.0) -> Dict[str, Any]:
    """Invoke the compiled C++ FLAT engine with a JSON payload and return parsed JSON."""
    if not ENGINE_PATH.exists():
        raise EngineError(
            f"Compiled C++ engine not found at '{ENGINE_PATH}'. "
            "Compile it using: g++ -std=c++17 -O2 cpp/*.cpp -o build/flat_engine.exe"
        )

    try:
        serialized = json.dumps(payload, ensure_ascii=False)
    except (TypeError, ValueError) as exc:
        raise EngineError(f"Failed to serialize request payload: {exc}") from exc

    try:
        proc = subprocess.run(
            [str(ENGINE_PATH)],
            input=serialized,
            capture_output=True,
            text=True,
            encoding="utf-8",
            timeout=timeout,
            check=False,
        )
    except subprocess.TimeoutExpired as exc:
        raise EngineError("C++ engine timed out while processing the request.") from exc
    except OSError as exc:
        raise EngineError(f"Failed to launch C++ engine: {exc}") from exc

    if proc.returncode != 0:
        stderr_msg = (proc.stderr or "").strip()
        raise EngineError(
            f"C++ engine exited with status {proc.returncode}"
            + (f": {stderr_msg}" if stderr_msg else ".")
        )

    raw_out = (proc.stdout or "").strip()
    if not raw_out:
        raise EngineError("C++ engine produced empty output.")

    try:
        return json.loads(raw_out)
    except json.JSONDecodeError as exc:
        raise EngineError(f"Invalid JSON returned by C++ engine: {exc}") from exc
