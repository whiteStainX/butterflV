#!/usr/bin/env python3
"""Extract Rack component marker coordinates from an SVG components layer."""

from __future__ import annotations

import argparse
from dataclasses import dataclass
from pathlib import Path
import re
import xml.etree.ElementTree as ET


SVG_NS = "http://www.w3.org/2000/svg"
INKSCAPE_NS = "http://www.inkscape.org/namespaces/inkscape"

HP_WIDTH_MM = 5.08
PANEL_HEIGHT_MM = 128.5

COLOR_KIND = {
    "#ff0000": "param",
    "#f00": "param",
    "red": "param",
    "rgb(255,0,0)": "param",
    "#00ff00": "input",
    "#0f0": "input",
    "lime": "input",
    "rgb(0,255,0)": "input",
    "#0000ff": "output",
    "#00f": "output",
    "blue": "output",
    "rgb(0,0,255)": "output",
    "#ff00ff": "light",
    "#f0f": "light",
    "magenta": "light",
    "rgb(255,0,255)": "light",
    "#ffff00": "widget",
    "#ff0": "widget",
    "yellow": "widget",
    "rgb(255,255,0)": "widget",
}


@dataclass(frozen=True)
class Marker:
    kind: str
    name: str
    shape: str
    cx: float | None = None
    cy: float | None = None
    x: float | None = None
    y: float | None = None
    width: float | None = None
    height: float | None = None


def parse_length(value: str | None) -> tuple[float, str]:
    if value is None:
        raise ValueError("missing length")
    match = re.match(r"\s*(-?\d*\.?\d+)\s*([a-zA-Z]*)\s*$", value)
    if not match:
        raise ValueError(f"invalid length: {value}")
    return float(match.group(1)), match.group(2)


def root_size_mm(root: ET.Element) -> tuple[float, float]:
    width, width_unit = parse_length(root.get("width"))
    height, height_unit = parse_length(root.get("height"))
    if width_unit == "mm" and height_unit == "mm":
        return width, height
    # Match Rack helper.py fallback for px/unitless legacy SVGs.
    return width * 25.4 / 75, height * 25.4 / 75


def view_box(root: ET.Element, width: float, height: float) -> tuple[float, float, float, float]:
    value = root.get("viewBox")
    if not value:
        return 0.0, 0.0, width, height
    parts = [float(p) for p in value.replace(",", " ").split()]
    if len(parts) != 4:
        raise ValueError(f"invalid viewBox: {value}")
    return parts[0], parts[1], parts[2], parts[3]


def find_components_layer(root: ET.Element) -> ET.Element:
    for group in root.iter(f"{{{SVG_NS}}}g"):
        labels = {
            group.get(f"{{{INKSCAPE_NS}}}label"),
            group.get("data-name"),
            group.get("id"),
        }
        if "components" in labels:
            return group
    raise ValueError('Could not find "components" layer')


def element_name(el: ET.Element) -> str:
    raw = (
        el.get(f"{{{INKSCAPE_NS}}}label")
        or el.get("data-name")
        or el.get("id")
        or ""
    )
    return raw.split("#", 1)[0]


def element_fill(el: ET.Element) -> str | None:
    fill = el.get("fill")
    if fill:
        return fill.strip().lower()
    style = el.get("style")
    if not style:
        return None
    for pair in style.split(";"):
        if ":" not in pair:
            continue
        key, value = pair.split(":", 1)
        if key.strip() == "fill":
            return value.strip().lower()
    return None


def map_x(value: float, view_x: float, view_w: float, root_w: float) -> float:
    return round((value - view_x) / view_w * root_w, 3)


def map_y(value: float, view_y: float, view_h: float, root_h: float) -> float:
    return round((value - view_y) / view_h * root_h, 3)


def extract_markers(svg_path: Path) -> tuple[float, float, list[Marker]]:
    root = ET.parse(svg_path).getroot()
    root_w, root_h = root_size_mm(root)
    view_x, view_y, view_w, view_h = view_box(root, root_w, root_h)
    group = find_components_layer(root)

    markers: list[Marker] = []
    for el in list(group):
        tag = el.tag.rsplit("}", 1)[-1]
        fill = element_fill(el)
        if not fill or fill not in COLOR_KIND:
            continue
        kind = COLOR_KIND[fill]
        name = element_name(el)

        if tag == "rect":
            raw_x = float(el.get("x", "0"))
            raw_y = float(el.get("y", "0"))
            raw_width = float(el.get("width", "0"))
            raw_height = float(el.get("height", "0"))
            x = map_x(raw_x, view_x, view_w, root_w)
            y = map_y(raw_y, view_y, view_h, root_h)
            width = round(raw_width / view_w * root_w, 3)
            height = round(raw_height / view_h * root_h, 3)
            markers.append(Marker(kind, name, "rect", x=x, y=y, width=width, height=height))
        elif tag in {"circle", "ellipse"}:
            raw_cx = float(el.get("cx", "0"))
            raw_cy = float(el.get("cy", "0"))
            markers.append(
                Marker(
                    kind,
                    name,
                    tag,
                    cx=map_x(raw_cx, view_x, view_w, root_w),
                    cy=map_y(raw_cy, view_y, view_h, root_h),
                )
            )

    markers.sort(key=lambda m: ((m.cy if m.cy is not None else m.y or 0), (m.cx if m.cx is not None else m.x or 0)))
    return root_w, root_h, markers


def format_report(svg_path: Path, width: float, height: float, markers: list[Marker]) -> str:
    lines = [
        f"# Layout Report: {svg_path}",
        "",
        "## Panel",
        "",
        f"- width: {width:.3f}mm",
        f"- height: {height:.3f}mm",
        f"- hp: {width / HP_WIDTH_MM:.3f}",
        "",
        "## Markers",
        "",
    ]
    for marker in markers:
        if marker.shape == "rect":
            lines.append(
                f"- {marker.kind} `{marker.name}` rect: "
                f"x {marker.x:.3f}, y {marker.y:.3f}, "
                f"w {marker.width:.3f}, h {marker.height:.3f}"
            )
        else:
            lines.append(
                f"- {marker.kind} `{marker.name}` centered: "
                f"x {marker.cx:.3f}, y {marker.cy:.3f}"
            )

    lines.extend(["", "## C++ Snippet", "", "```cpp"])
    for marker in markers:
        if marker.kind == "param" and marker.cx is not None:
            lines.append(f"// {marker.name}")
            lines.append(f"// addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec({marker.cx:.3f}, {marker.cy:.3f})), module, VScope::{marker.name}_PARAM));")
        elif marker.kind == "input" and marker.cx is not None:
            lines.append(f"// {marker.name}")
            lines.append(f"// addInput(createInputCentered<ThemedPJ301MPort>(mm2px(Vec({marker.cx:.3f}, {marker.cy:.3f})), module, VScope::{marker.name}_INPUT));")
        elif marker.kind == "output" and marker.cx is not None:
            lines.append(f"// {marker.name}")
            lines.append(f"// addOutput(createOutputCentered<ThemedPJ301MPort>(mm2px(Vec({marker.cx:.3f}, {marker.cy:.3f})), module, VScope::{marker.name}_OUTPUT));")
        elif marker.kind == "widget" and marker.shape == "rect":
            lines.append(f"// {marker.name}")
            lines.append(f"// Widget pos: mm2px(Vec({marker.x:.3f}, {marker.y:.3f}))")
            lines.append(f"// Widget size: mm2px(Vec({marker.width:.3f}, {marker.height:.3f}))")
    lines.append("```")
    lines.append("")
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("svg", type=Path, help="Panel SVG path")
    parser.add_argument("--output", type=Path, help="Report output path")
    args = parser.parse_args()

    width, height, markers = extract_markers(args.svg)
    report = format_report(args.svg, width, height, markers)

    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(report, encoding="utf-8")
        print(f"Wrote {args.output}")
    else:
        print(report)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

