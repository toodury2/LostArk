"""Explicit Unreal Editor Python entry point. The PowerShell runner owns this process."""

import importlib
import json
import os
from pathlib import Path
import sys
import time
import traceback

import unreal as u


ROOT = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "Utilities"))
sys.path.insert(0, str(ROOT / "Scenarios"))

from pie import Session, Unverified

request = json.loads(Path(os.environ["LOSTARK_VERIFY_REQUEST"]).read_text(encoding="utf-8-sig"))
events = Path(request["events"])


def emit(kind, **data):
    with events.open("a", encoding="utf-8") as stream:
        stream.write(json.dumps({"event": kind, **data}, ensure_ascii=False) + "\n")


def execute():
    blueprint_failed = False
    for spec in request["scenarios"]:
        scenario = spec["id"]
        if blueprint_failed:
            emit("result", id=scenario, status="NOT RUN", actual="선행 Blueprint 검증 실패", seconds=0)
            continue
        emit("start", id=scenario)
        started = time.monotonic()
        session = Session()
        status = "PASS"
        try:
            entry = importlib.import_module(spec["module"]).run
            result = entry(session, scenario)
            actual = (yield from result) if hasattr(result, "send") else result
            if not isinstance(actual, str) or not actual.strip():
                raise RuntimeError("시나리오가 명시적 관측 결과를 반환하지 않음")
        except Unverified as exc:
            status, actual = "NOT VERIFIED", str(exc)
        except Exception as exc:
            status, actual = "FAIL", f"{type(exc).__name__}: {exc}"
            u.log_error(traceback.format_exc())
        cleanup_failed = False
        try:
            yield from session.cleanup()
        except Exception as exc:
            status, actual = "FAIL", f"{actual}; PIE 정리 실패: {exc}"
            cleanup_failed = True
            u.log_error(traceback.format_exc())
        emit("result", id=scenario, status=status, actual=actual,
             seconds=round(time.monotonic() - started, 2), evidence=session.evidence)
        blueprint_failed = scenario == "blueprints" and status != "PASS"
        if cleanup_failed:
            raise RuntimeError("PIE 격리를 잃어 남은 시나리오 중단")


runner = execute()
resume_at = 0.


def tick(_):
    global resume_at
    if time.monotonic() < resume_at:
        return
    try:
        resume_at = time.monotonic() + next(runner)
        return
    except StopIteration:
        emit("complete")
    except Exception as exc:
        u.log_error(traceback.format_exc())
        emit("fatal", actual=str(exc))
    u.unregister_slate_post_tick_callback(handle)
    u.EditorPythonScripting.set_keep_python_script_alive(False)
    editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
    u.SystemLibrary.execute_console_command(editor.get_editor_world(), "QUIT_EDITOR")


u.EditorPythonScripting.set_keep_python_script_alive(True)
handle = u.register_slate_post_tick_callback(tick)
