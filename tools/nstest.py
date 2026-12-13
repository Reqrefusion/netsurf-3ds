import argparse
import asyncio
import json
import os
import shutil
import subprocess
import time
from pathlib import Path

ROOT = Path(r"C:\Users\furka\Documents\Codex\2026-11-28\bloom-par-lt-s-azahar-resminde\outputs\netsurf-3ds-windows")
AZAHAR_PS1 = str(ROOT / "tools" / "azahar.ps1")
ROM_PATH = str(ROOT / "netsurf" / "nsfb.3dsx")
SCRATCH_ROOT = Path(r"C:\Users\furka\.gemini\antigravity\brain\d377a391-3936-4f1b-8888-f8e9d85551e9\scratch")
REAL_SDMC = Path(os.environ["APPDATA"]) / "Azahar" / "sdmc"


def ps_cmd(*args: str) -> str:
    res = subprocess.run(
        ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", AZAHAR_PS1, *args],
        capture_output=True,
        text=True,
        timeout=45,
    )
    return (res.stdout + res.stderr).strip()


def run_ps1_case(args):
    out_dir = SCRATCH_ROOT / "runs" / f"{args.case}_{args.tag}"
    if out_dir.exists():
        shutil.rmtree(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    ns_dir = REAL_SDMC / ".netsurf"
    ns_dir.mkdir(parents=True, exist_ok=True)
    choices_path = ns_dir / "Choices"
    js_path = ns_dir / "javascript"
    log_path = REAL_SDMC / "nsfb.log"

    choices_bak = choices_path.read_bytes() if choices_path.exists() else None
    js_bak = js_path.read_bytes() if js_path.exists() else None

    try:
        choices_path.write_text(f"homepage_url:{args.url}\n", encoding="utf-8", newline="\n")
        js_path.write_text("1" if args.js else "0", encoding="utf-8", newline="\n")
        if log_path.exists():
            log_path.unlink()

        print("START:", ps_cmd("start", "-File", ROM_PATH))

        # Wait for page load or timeout
        deadline = time.time() + args.wait
        time.sleep(min(8.0, args.wait))
        while time.time() < deadline:
            time.sleep(2.0)

        for i in range(args.scrolls + 1):
            cap_path = out_dir / f"shot_{i}.png"
            print(f"CAP_{i}:", ps_cmd("capture", "-Out", str(cap_path)))
            if i < args.scrolls:
                print(f"DRAG_{i}:", ps_cmd("drag", "-Screen", "bottom", "-X", "160", "-Y", "200", "-X2", "160", "-Y2", "40"))
                time.sleep(1.5)

        if args.tap:
            tx, ty = map(int, args.tap.split(","))
            print("TAP:", ps_cmd("tap", "-Screen", "bottom", "-X", str(tx), "-Y", str(ty)))
            time.sleep(8.0)
            print("CAP_TAP:", ps_cmd("capture", "-Out", str(out_dir / "shot_tap.png")))

    finally:
        # Try graceful close first so emulator flushes SD card buffers
        subprocess.run(
            [
                "powershell",
                "-NoProfile",
                "-Command",
                "$p = Get-Process azahar -ErrorAction SilentlyContinue; if ($p) { $p | ForEach-Object { [void]$_.CloseMainWindow() }; Wait-Process -Name azahar -Timeout 5 -ErrorAction SilentlyContinue }",
            ],
            capture_output=True,
            timeout=15,
        )
        print("STOP:", ps_cmd("stop"))
        time.sleep(0.5)
        if log_path.exists():
            shutil.copy2(log_path, out_dir / "nsfb.log")
        if choices_bak is not None:
            choices_path.write_bytes(choices_bak)
        elif choices_path.exists():
            choices_path.unlink()
        if js_bak is not None:
            js_path.write_bytes(js_bak)
        elif js_path.exists():
            js_path.unlink()


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--case", required=True)
    p.add_argument("--url", required=True)
    p.add_argument("--js", type=int, default=1)
    p.add_argument("--tag", default="before")
    p.add_argument("--wait", type=float, default=25.0)
    p.add_argument("--scrolls", type=int, default=2)
    p.add_argument("--tap", default="")
    args = p.parse_args()
    run_ps1_case(args)


if __name__ == "__main__":
    main()
