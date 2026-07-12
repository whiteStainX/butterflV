#!/usr/bin/env python3
"""Generate a simple Rack/Inkscape-compatible starter panel SVG.

The generated SVG is intentionally plain. It gives us the correct Eurorack
physical size and a components layer that Rack SDK helper.py can read.
"""

from __future__ import annotations

import argparse
from dataclasses import dataclass
from pathlib import Path
import xml.etree.ElementTree as ET


SVG_NS = "http://www.w3.org/2000/svg"
INKSCAPE_NS = "http://www.inkscape.org/namespaces/inkscape"
SODIPODI_NS = "http://sodipodi.sourceforge.net/DTD/sodipodi-0.dtd"

ET.register_namespace("", SVG_NS)
ET.register_namespace("inkscape", INKSCAPE_NS)
ET.register_namespace("sodipodi", SODIPODI_NS)

HP_WIDTH_MM = 5.08
PANEL_HEIGHT_MM = 128.5


@dataclass(frozen=True)
class CircleMarker:
    name: str
    kind: str
    cx: float
    cy: float
    r: float = 1.5


@dataclass(frozen=True)
class RectMarker:
    name: str
    kind: str
    x: float
    y: float
    width: float
    height: float


KIND_FILL = {
    "param": "#ff0000",
    "input": "#00ff00",
    "output": "#0000ff",
    "light": "#ff00ff",
    "widget": "#ffff00",
}


def qname(namespace: str, tag: str) -> str:
    return f"{{{namespace}}}{tag}"


def add_layer(root: ET.Element, label: str, hidden: bool = False) -> ET.Element:
    attrs = {
        "id": label,
        qname(INKSCAPE_NS, "groupmode"): "layer",
        qname(INKSCAPE_NS, "label"): label,
    }
    if hidden:
        attrs["style"] = "display:none"
    return ET.SubElement(root, qname(SVG_NS, "g"), attrs)


def add_rect(parent: ET.Element, **attrs: object) -> ET.Element:
    return ET.SubElement(parent, qname(SVG_NS, "rect"), {k: str(v) for k, v in attrs.items()})


def add_circle(parent: ET.Element, **attrs: object) -> ET.Element:
    return ET.SubElement(parent, qname(SVG_NS, "circle"), {k: str(v) for k, v in attrs.items()})


def default_vscope_markers(width: float) -> tuple[list[CircleMarker], list[RectMarker]]:
    circles = [
        CircleMarker("LISSAJOUS", "param", 8.643, 80.603),
        CircleMarker("X_SCALE", "param", 24.897, 80.551),
        CircleMarker("Y_SCALE", "param", 41.147, 80.551),
        CircleMarker("TRIG_MODE", "param", 57.397, 80.521),
        CircleMarker("TIME", "param", 8.643, 96.819),
        CircleMarker("X_POS", "param", 24.897, 96.789),
        CircleMarker("Y_POS", "param", 41.147, 96.815),
        CircleMarker("THRESH", "param", 57.397, 96.815),
        CircleMarker("X_IN", "input", 8.643, 113.115),
        CircleMarker("Y_IN", "input", 33.023, 113.115),
        CircleMarker("TRIG_IN", "input", 57.397, 113.115),
        CircleMarker("X_OUT", "output", 20.833, 113.115),
        CircleMarker("Y_OUT", "output", 45.212, 113.115),
    ]
    rects = [
        RectMarker("SCOPE_DISPLAY", "widget", 0.0, 13.039, width, 55.88),
    ]
    return circles, rects


def build_svg(module: str, hp: int, color: str, include_vscope_markers: bool) -> ET.ElementTree:
    width = round(hp * HP_WIDTH_MM, 3)
    height = PANEL_HEIGHT_MM
    root = ET.Element(
        qname(SVG_NS, "svg"),
        {
            "width": f"{width:g}mm",
            "height": f"{height:g}mm",
            "viewBox": f"0 0 {width:g} {height:g}",
            "version": "1.1",
            "id": f"{module}-panel",
        },
    )

    panel = add_layer(root, "panel")
    add_rect(panel, x=0, y=0, width=width, height=height, fill=color)
    add_rect(panel, x=4, y=13, width=width - 8, height=55.88, rx=2.8, fill="#101719")
    add_rect(panel, x=4, y=71.5, width=width - 8, height=32.4, rx=2, fill="#efb631")
    add_rect(panel, x=4, y=106, width=width - 8, height=17.6, rx=2, fill="#101719")

    add_layer(root, "labels")
    components = add_layer(root, "components", hidden=True)

    circles: list[CircleMarker] = []
    rects: list[RectMarker] = []
    if include_vscope_markers:
        circles, rects = default_vscope_markers(width)

    for marker in rects:
        add_rect(
            components,
            id=marker.name,
            x=marker.x,
            y=marker.y,
            width=marker.width,
            height=marker.height,
            fill=KIND_FILL[marker.kind],
        )

    for marker in circles:
        add_circle(
            components,
            id=marker.name,
            cx=marker.cx,
            cy=marker.cy,
            r=marker.r,
            fill=KIND_FILL[marker.kind],
        )

    add_layer(root, "notes", hidden=True)
    return ET.ElementTree(root)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("module", help="Module slug, e.g. VScope")
    parser.add_argument("--hp", type=int, required=True, help="Panel width in HP")
    parser.add_argument("--color", default="#faca0f", help="Panel body color")
    parser.add_argument("--output", type=Path, help="Output SVG path")
    parser.add_argument(
        "--vscope-markers",
        action="store_true",
        help="Include current V Scope component markers",
    )
    parser.add_argument("--force", action="store_true", help="Overwrite existing output")
    args = parser.parse_args()

    output = args.output or Path("res") / "panels" / f"{args.module}.svg"
    if output.exists() and not args.force:
        parser.error(f"{output} already exists. Use --force to overwrite.")

    output.parent.mkdir(parents=True, exist_ok=True)
    tree = build_svg(args.module, args.hp, args.color, args.vscope_markers)
    ET.indent(tree, space="  ")
    tree.write(output, encoding="utf-8", xml_declaration=True)
    print(f"Wrote {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
