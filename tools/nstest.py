import argparse
import asyncio
import json
import os
import shutil
from pathlib import Path

from mcp import ClientSession
from mcp.client.stdio import StdioServerParameters, stdio_client

ROOT = Path(r"C:\Users\furka\Documents\Codex\2026-11-28\bloom-par-lt-s-azahar-resminde\outputs\netsurf-3ds-windows")
AZAHAR_MCP_DIR = Path(r"C:\Users\furka\.gemini\antigravity\scratch\azahar-mcp")
AZAHAR_EXE = r"C:\Program Files\Azahar\azahar.exe"
ROM_PATH = str(ROOT / "netsurf" / "nsfb.3dsx")
SCRATCH_ROOT = Path(r"C:\Users\furka\.gemini\antigravity\brain\d377a391-3936-4f1b-8888-f8e9d85551e9\scratch")


def make_sd_fixture(case_id: str, url: str, js: int) -> Path:
    sd = SCRATCH_ROOT / f"sd_{case_id}"
    ns = sd / ".netsurf"
    ns.mkdir(parents=True, exist_ok=True)
    (ns / "Choices").write_text(f"homepage_url:{url}\n", encoding="utf-8", newline="\n")
    (ns / "javascript").write_text("1" if js else "0", encoding="utf-8", newline="\n")
    return sd


def extract_json(result) -> dict:
    for item in getattr(result, "content", []) or []:
        txt = getattr(item, "text", None)
        if txt:
            try:
                return json.loads(txt)
            except Exception:
                return {"raw": txt}
    return {}


async def run_mcp_case(args):
    out_dir = SCRATCH_ROOT / "runs" / f"{args.case}_{args.tag}"
    if out_dir.exists():
        shutil.rmtree(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    sd_dir = make_sd_fixture(args.case, args.url, args.js)

    env = os.environ.copy()
    env["AZAHAR_PATH"] = AZAHAR_EXE

    params = StdioServerParameters(
        command="uv",
        args=["--directory", str(AZAHAR_MCP_DIR), "run", "--locked", "azahar-mcp"],
        env=env,
    )

    async with stdio_client(params) as (read, write):
        async with ClientSession(read, write) as session:
            await session.initialize()
            launched = False
            try:
                res = await session.call_tool(
                    "azahar_launch",
                    {
                        "rom_path": ROM_PATH,
                        "is_new_3ds": True,
                        "sdmc_mode": "copy",
                        "source_sdmc": str(sd_dir),
                        "app_logs": ["nsfb.log"],
                        "log_archive_dir": str(out_dir),
                    },
                )
                launch_info = extract_json(res)
                print("LAUNCH:", json.dumps(launch_info, ensure_ascii=False))
                if getattr(res, "isError", False):
                    raise RuntimeError(f"azahar_launch failed: {launch_info}")
                launched = True

                await asyncio.sleep(args.wait)

                for i in range(args.scrolls + 1):
                    shot_res = await session.call_tool(
                        "azahar_screenshot",
                        {"split": True, "backend": args.backend, "inline": False},
                    )
                    shot_info = extract_json(shot_res)
                    print(f"SHOT_{i}:", json.dumps(shot_info, ensure_ascii=False))
                    for key in ("full", "top", "bottom"):
                        p = shot_info.get(key)
                        if p and Path(p).exists():
                            shutil.copy2(p, out_dir / f"shot_{i}_{key}.png")

                    if i < args.scrolls:
                        drag_res = await session.call_tool(
                            "azahar_touch_drag",
                            {"x1": 160, "y1": 200, "x2": 160, "y2": 40, "duration_ms": 300},
                        )
                        print(f"DRAG_{i}:", json.dumps(extract_json(drag_res), ensure_ascii=False))
                        await asyncio.sleep(1.5)

                if args.tap:
                    tx, ty = map(int, args.tap.split(","))
                    tap_res = await session.call_tool("azahar_touch_tap", {"x": tx, "y": ty})
                    print("TAP:", json.dumps(extract_json(tap_res), ensure_ascii=False))
                    await asyncio.sleep(6.0)
                    shot_res = await session.call_tool(
                        "azahar_screenshot",
                        {"split": True, "backend": args.backend, "inline": False},
                    )
                    shot_info = extract_json(shot_res)
                    print("SHOT_TAP:", json.dumps(shot_info, ensure_ascii=False))
                    for key in ("full", "top", "bottom"):
                        p = shot_info.get(key)
                        if p and Path(p).exists():
                            shutil.copy2(p, out_dir / f"shot_tap_{key}.png")

                logs_res = await session.call_tool(
                    "azahar_read_logs",
                    {"from_start": True, "max_lines": 400},
                )
                (out_dir / "mcp_logs.json").write_text(
                    json.dumps(extract_json(logs_res), indent=2, ensure_ascii=False),
                    encoding="utf-8",
                )
            finally:
                if launched:
                    stop_res = await session.call_tool("azahar_stop", {"label": args.case})
                    print("STOP:", json.dumps(extract_json(stop_res), ensure_ascii=False))


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--case", required=True)
    p.add_argument("--url", required=True)
    p.add_argument("--js", type=int, default=1)
    p.add_argument("--tag", default="mcp")
    p.add_argument("--wait", type=float, default=25.0)
    p.add_argument("--scrolls", type=int, default=2)
    p.add_argument("--tap", default="")
    p.add_argument("--backend", default="rpc")
    args = p.parse_args()
    asyncio.run(run_mcp_case(args))


if __name__ == "__main__":
    main()
