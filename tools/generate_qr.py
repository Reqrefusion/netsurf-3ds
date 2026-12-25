#!/usr/bin/env python3
"""Generate crisp, 3DS FBI-friendly QR code PNGs for CIA direct downloads."""

import argparse
import shutil
import subprocess
import sys
from pathlib import Path


def generate_raw_qr(url: str, out_path: Path, scale: int = 8, margin: int = 4) -> None:
    if shutil.which("qrencode"):
        subprocess.run(
            [
                "qrencode",
                "-o",
                str(out_path),
                "-s",
                str(scale),
                "-m",
                str(margin),
                "-l",
                "M",
                url,
            ],
            check=True,
        )
        return

    try:
        import qrcode  # type: ignore

        qr = qrcode.QRCode(
            version=None,
            error_correction=qrcode.constants.ERROR_CORRECT_M,
            box_size=scale,
            border=margin,
        )
        qr.add_data(url)
        qr.make(fit=True)
        img = qr.make_image(fill_color="black", back_color="white")
        img.save(out_path)
        return
    except ImportError:
        pass

    sys.exit("Error: neither 'qrencode' nor Python 'qrcode' module is available.")


def add_caption(img_path: Path, label: str) -> None:
    if not label:
        return
    try:
        from PIL import Image, ImageDraw, ImageFont  # type: ignore
    except ImportError:
        return

    qr = Image.open(img_path).convert("RGB")
    pad_bottom = 36
    canvas = Image.new("RGB", (qr.width, qr.height + pad_bottom), "white")
    canvas.paste(qr, (0, 0))
    draw = ImageDraw.Draw(canvas)
    font = ImageFont.load_default()
    bbox = draw.textbbox((0, 0), label, font=font)
    tw = bbox[2] - bbox[0]
    th = bbox[3] - bbox[1]
    x = max(8, (canvas.width - tw) // 2)
    y = qr.height + max(2, (pad_bottom - th) // 2 - 4)
    draw.text((x, y), label, fill="black", font=font)
    canvas.save(img_path)


def main() -> None:
    parser = argparse.ArgumentParser(description="Generate FBI QR code PNG for a 3DS CIA URL.")
    parser.add_argument("--url", required=True, help="Direct HTTPS download URL for the .cia file")
    parser.add_argument("--output", required=True, help="Output PNG path")
    parser.add_argument("--label", default="", help="Optional caption drawn below the QR code")
    parser.add_argument("--scale", type=int, default=8, help="Pixel size per QR module")
    parser.add_argument("--margin", type=int, default=4, help="Quiet zone width in modules")
    args = parser.parse_args()

    out = Path(args.output)
    out.parent.mkdir(parents=True, exist_ok=True)
    generate_raw_qr(args.url, out, scale=args.scale, margin=args.margin)
    add_caption(out, args.label)
    print(f"Generated QR code: {out} -> {args.url}")


if __name__ == "__main__":
    main()
