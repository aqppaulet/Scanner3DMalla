"""Genera una previsualización reproducible del OBJ sin depender de un visor externo."""

from __future__ import annotations

import math
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


def font(size):
    try:
        return ImageFont.truetype("C:/Windows/Fonts/arial.ttf", size)
    except OSError:
        return ImageFont.load_default()


def load_obj(path: Path):
    vertices = []
    faces = []
    with path.open("r", encoding="utf-8", errors="ignore") as handle:
        for line in handle:
            if line.startswith("v "):
                _, x, y, z, *_ = line.split()
                vertices.append((float(x), float(y), float(z)))
            elif line.startswith("f "):
                face = [int(part.split("/")[0]) - 1 for part in line.split()[1:4]]
                if len(face) == 3:
                    faces.append(tuple(face))
    return vertices, faces


def rotate(point, yaw, pitch):
    x, y, z = point
    cy, sy = math.cos(yaw), math.sin(yaw)
    x, z = cy * x + sy * z, -sy * x + cy * z
    cp, sp = math.cos(pitch), math.sin(pitch)
    y, z = cp * y - sp * z, sp * y + cp * z
    return x, y, z


def render_view(vertices, faces, size, yaw, pitch, title):
    width, height = size
    background = (10, 18, 31)
    image = Image.new("RGB", size, background)
    draw = ImageDraw.Draw(image)
    mins = [min(v[i] for v in vertices) for i in range(3)]
    maxs = [max(v[i] for v in vertices) for i in range(3)]
    center = tuple((mins[i] + maxs[i]) * 0.5 for i in range(3))
    extent = max(maxs[i] - mins[i] for i in range(3))
    normalized = [
        tuple((v[i] - center[i]) / max(extent, 1e-9) for i in range(3))
        for v in vertices
    ]
    rotated = [rotate(v, yaw, pitch) for v in normalized]
    scale = min(width, height) * 0.78
    projected = [
        (width * 0.5 + v[0] * scale, height * 0.54 - v[1] * scale, v[2])
        for v in rotated
    ]
    light = (0.35, 0.65, 0.68)
    triangles = []
    for face in faces:
        a, b, c = (rotated[i] for i in face)
        ab = (b[0] - a[0], b[1] - a[1], b[2] - a[2])
        ac = (c[0] - a[0], c[1] - a[1], c[2] - a[2])
        normal = (
            ab[1] * ac[2] - ab[2] * ac[1],
            ab[2] * ac[0] - ab[0] * ac[2],
            ab[0] * ac[1] - ab[1] * ac[0],
        )
        length = math.sqrt(sum(value * value for value in normal))
        if length < 1e-12:
            continue
        normal = tuple(value / length for value in normal)
        brightness = 0.26 + 0.74 * abs(sum(normal[i] * light[i] for i in range(3)))
        color = (
            int(30 + 45 * brightness),
            int(92 + 105 * brightness),
            int(142 + 105 * brightness),
        )
        depth = sum(projected[i][2] for i in face) / 3
        triangles.append((depth, [projected[i][:2] for i in face], color))
    triangles.sort(key=lambda item: item[0])
    for _, polygon, color in triangles:
        draw.polygon(polygon, fill=color)
    draw.rounded_rectangle((18, 16, width - 18, 60), 12, fill=(16, 30, 50), outline=(46, 102, 150))
    draw.text((34, 29), title, fill=(225, 238, 250), font=font(18))
    return image


def main():
    source = Path(sys.argv[1] if len(sys.argv) > 1 else "assets/models/shining_scan_reconstructed.obj")
    target = Path(sys.argv[2] if len(sys.argv) > 2 else "docs/images/model_preview.png")
    vertices, faces = load_obj(source)
    canvas = Image.new("RGB", (1600, 900), (6, 12, 23))
    views = [
        (math.radians(-38), math.radians(20), "Vista isométrica"),
        (0.0, math.radians(90), "Vista superior"),
        (0.0, 0.0, "Vista frontal"),
    ]
    for index, (yaw, pitch, title) in enumerate(views):
        view = render_view(vertices, faces, (520, 740), yaw, pitch, title)
        canvas.paste(view, (10 + index * 530, 110))
    draw = ImageDraw.Draw(canvas)
    draw.text((42, 35), "MALLA RECONSTRUIDA - SHINING 3D", fill=(240, 247, 255), font=font(28))
    draw.text(
        (44, 76),
        f"{len(vertices):,} vértices  |  {len(faces):,} caras  |  fuente: 37 capturas RGE registradas",
        fill=(105, 184, 231),
        font=font(18),
    )
    target.parent.mkdir(parents=True, exist_ok=True)
    canvas.save(target)
    print(target.resolve())


if __name__ == "__main__":
    main()
