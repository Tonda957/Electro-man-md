#!/usr/bin/env python3
"""Convert the original Electro Man Level 1 assets into SGDK PNG resources."""

import argparse
import ast
from collections import Counter
import math
from pathlib import Path
import struct
import zlib


SCREEN_COLUMNS = 13
SCREEN_ROWS = 8
SCREEN_COUNT = 256
SPRITES_PER_SET = 64
SPRITE_PIXELS = 24 * 24
SPRITE_RECORD_SIZE = 8 + 288 + 48 + 32 + 32 + 32 + 48
ATLAS_COLUMNS = 16


def read_palette(palette_script):
    tree = ast.parse(palette_script.read_text(encoding="utf-8"))
    for node in tree.body:
        if isinstance(node, ast.Assign) and any(
            isinstance(target, ast.Name) and target.id == "palette"
            for target in node.targets
        ):
            palette = ast.literal_eval(node.value)
            if len(palette) != 256:
                raise ValueError(f"Expected 256 VGA colors, found {len(palette)}")
            return [tuple(component * 4 for component in color) for color in palette]
    raise ValueError(f"Could not find the VGA palette in {palette_script}")


def decode_plane(data, offset):
    if offset is None:
        return None
    if offset >= len(data):
        raise ValueError(f"Level plane offset {offset} is outside level data")

    vertical = data[offset] > 127
    position = offset + 1
    values = []
    while len(values) < SCREEN_COLUMNS * SCREEN_ROWS:
        if position >= len(data):
            raise ValueError("Unexpected end of compressed level plane")
        encoded = data[position]
        value = encoded & 0x7F
        position += 1
        repeat = 1
        if encoded > 127:
            if position >= len(data):
                raise ValueError("Missing run length in compressed level plane")
            repeat += data[position]
            position += 1
        values.extend([value] * min(repeat, SCREEN_COLUMNS * SCREEN_ROWS - len(values)))

    result = [0] * (SCREEN_COLUMNS * SCREEN_ROWS)
    for index, value in enumerate(values):
        if vertical:
            x, y = divmod(index, SCREEN_ROWS)
        else:
            y, x = divmod(index, SCREEN_COLUMNS)
        result[y * SCREEN_COLUMNS + x] = value
    return result


def read_level(path):
    data = path.read_bytes()
    if len(data) < 324:
        raise ValueError(f"Level file is too short: {path}")

    names = []
    for start in (32, 41):
        names.append(data[start:start + 9].split(b"\0", 1)[0].decode("ascii").lower())
    params = data[50:66]
    screen_table = data[66:322]
    position = 322
    future_size = int.from_bytes(data[position:position + 2], "little")
    position += 2 + future_size
    if position > len(data):
        raise ValueError("Invalid level header length")

    offsets = []
    for screen in range(SCREEN_COUNT):
        if screen_table[screen] == 0:
            offsets.append(None)
            continue
        raw_offsets = struct.unpack_from("<4H", data, position)
        position += 16
        offsets.append(tuple(value - 2048 if value else None for value in raw_offsets))

    level_data = data[position:]
    screens = []
    for screen_number, screen_offsets in enumerate(offsets):
        if screen_offsets is None:
            screens.append(None)
            continue
        planes = [decode_plane(level_data, offset) for offset in screen_offsets]
        screens.append(planes)
    return names, params, screens


def read_sprite_set(path):
    data = path.read_bytes()
    position = 32 + 16 + 32 + 16 + 512 + 256
    if position + 2 > len(data):
        raise ValueError(f"Sprite file is too short: {path}")
    future_size = int.from_bytes(data[position:position + 2], "little")
    position += 2 + future_size
    sprites = []

    for index in range(SPRITES_PER_SET):
        if position >= len(data):
            raise ValueError(f"Missing sprite {index} in {path}")
        used = data[position]
        position += 1
        if used == 0xFF:
            sprites.append(None)
            continue
        record = data[position:position + SPRITE_RECORD_SIZE]
        if len(record) != SPRITE_RECORD_SIZE:
            raise ValueError(f"Truncated sprite {index} in {path}")
        position += SPRITE_RECORD_SIZE
        packed_pixels = record[8:8 + 288]
        vga_colors = record[8 + 288:8 + 288 + 16]
        pixels = bytearray(SPRITE_PIXELS)
        pixel_index = 0
        for packed in packed_pixels:
            for color_index in (packed >> 4, packed & 0x0F):
                color = vga_colors[color_index]
                pixels[pixel_index] = color
                pixel_index += 1
        sprites.append(bytes(pixels))
    return sprites


def median_palette(source_palette, histogram):
    colors = []
    for index, count in histogram.items():
        if index != 0 and count:
            colors.append((source_palette[index], count))
    if not colors:
        return [(0, 0, 0)] * 15

    boxes = [colors]
    while len(boxes) < 15:
        candidates = []
        for box_index, box in enumerate(boxes):
            if len(box) < 2:
                continue
            ranges = [
                max(item[0][channel] for item in box)
                - min(item[0][channel] for item in box)
                for channel in range(3)
            ]
            weight = sum(item[1] for item in box)
            candidates.append((max(ranges) * weight, box_index, ranges.index(max(ranges))))
        if not candidates:
            break
        _, box_index, channel = max(candidates)
        box = sorted(boxes.pop(box_index), key=lambda item: item[0][channel])
        halfway = (sum(item[1] for item in box) + 1) // 2
        accumulated = 0
        split_at = 1
        for split_at, item in enumerate(box, start=1):
            accumulated += item[1]
            if accumulated >= halfway:
                break
        split_at = min(max(split_at, 1), len(box) - 1)
        boxes.extend((box[:split_at], box[split_at:]))

    result = []
    for box in boxes:
        weight = sum(item[1] for item in box)
        result.append(tuple(
            (sum(color[channel] * count for color, count in box) + weight // 2) // weight
            for channel in range(3)
        ))
    while len(result) < 15:
        result.append(result[-1])
    return result


def make_translation(source_palette, colors):
    translated = bytearray(256)
    for source_index in range(1, 256):
        rgb = source_palette[source_index]
        translated[source_index] = min(
            range(15),
            key=lambda index: sum(
                (rgb[channel] - colors[index][channel]) ** 2 for channel in range(3)
            ),
        ) + 1
    return bytes(translated)


def write_chunk(output, chunk_type, data):
    output.write(struct.pack(">I", len(data)))
    output.write(chunk_type)
    output.write(data)
    output.write(struct.pack(">I", zlib.crc32(chunk_type + data) & 0xFFFFFFFF))


def pack_4bpp(row):
    packed = bytearray((len(row) + 1) // 2)
    for index in range(0, len(row), 2):
        high = row[index] & 0x0F
        low = row[index + 1] & 0x0F if index + 1 < len(row) else 0
        packed[index // 2] = (high << 4) | low
    return packed


def write_indexed_png(path, width, height, rows, palette):
    with path.open("wb") as output:
        output.write(b"\x89PNG\r\n\x1a\n")
        write_chunk(
            output,
            b"IHDR",
            struct.pack(">IIBBBBB", width, height, 4, 3, 0, 0, 0),
        )
        write_chunk(output, b"PLTE", bytes(component for color in palette for component in color))
        write_chunk(output, b"tRNS", b"\x00")
        compressor = zlib.compressobj(9)
        for row in rows:
            compressed = compressor.compress(b"\x00" + pack_4bpp(row))
            if compressed:
                write_chunk(output, b"IDAT", compressed)
        compressed = compressor.flush()
        if compressed:
            write_chunk(output, b"IDAT", compressed)
        write_chunk(output, b"IEND", b"")


def convert(level_path, sprites_dir, palette_script, output_dir):
    names, _, screens = read_level(level_path)
    sprite_sets = [
        read_sprite_set(sprites_dir / f"{name}.ggs") for name in names
    ]
    sprites = sprite_sets[0] + sprite_sets[1]

    active_screens = [index for index, screen in enumerate(screens) if screen is not None]
    if not active_screens:
        raise ValueError(f"No active screens in {level_path}")
    map_width_screens = max(index % 16 for index in active_screens) + 1
    map_height_screens = max(index // 16 for index in active_screens) + 1
    map_width = map_width_screens * SCREEN_COLUMNS
    map_height = map_height_screens * SCREEN_ROWS
    pixel_width = map_width * 24
    pixel_height = map_height * 24
    pixels = bytearray(pixel_width * pixel_height)
    blank_tile = bytes(SPRITE_PIXELS)
    unique_tiles = [blank_tile]
    tile_ids = {blank_tile: 0}
    composite_cache = {}

    for screen_number, planes in enumerate(screens):
        if planes is None:
            continue
        screen_x = (screen_number % 16) * SCREEN_COLUMNS
        screen_y = (screen_number // 16) * SCREEN_ROWS
        for cell in range(SCREEN_COLUMNS * SCREEN_ROWS):
            layer_ids = tuple(
                plane[cell] if plane is not None else 0 for plane in planes
            )
            composite = composite_cache.get(layer_ids)
            if composite is None:
                image = bytearray(SPRITE_PIXELS)
                for sprite_id in layer_ids:
                    if sprite_id == 0:
                        continue
                    if sprite_id >= len(sprites) or sprites[sprite_id] is None:
                        raise ValueError(
                            f"Level references missing sprite {sprite_id} "
                            f"on screen {screen_number}"
                        )
                    sprite = sprites[sprite_id]
                    for pixel, color in enumerate(sprite):
                        if color:
                            image[pixel] = color
                composite = bytes(image)
                composite_cache[layer_ids] = composite

            tile_id = tile_ids.get(composite)
            if tile_id is None:
                tile_id = len(unique_tiles)
                tile_ids[composite] = tile_id
                unique_tiles.append(composite)

            map_x = screen_x + cell % SCREEN_COLUMNS
            map_y = screen_y + cell // SCREEN_COLUMNS
            x_offset = map_x * 24
            y_offset = map_y * 24
            for row in range(24):
                start = (y_offset + row) * pixel_width + x_offset
                pixels[start:start + 24] = composite[row * 24:(row + 1) * 24]

    source_palette = read_palette(palette_script)
    histogram = Counter(pixels)
    colors = median_palette(source_palette, histogram)
    translation = make_translation(source_palette, colors)
    output_palette = [(0, 0, 0)] + colors
    output_dir.mkdir(parents=True, exist_ok=True)

    map_pixels = bytearray(pixels).translate(translation)
    map_path = output_dir / "level1_map.png"
    map_rows = (
        map_pixels[row * pixel_width:(row + 1) * pixel_width]
        for row in range(pixel_height)
    )
    write_indexed_png(map_path, pixel_width, pixel_height, map_rows, output_palette)

    atlas_rows = math.ceil(len(unique_tiles) / ATLAS_COLUMNS)
    atlas_width = ATLAS_COLUMNS * 24
    atlas_height = atlas_rows * 24

    def atlas_scanlines():
        for tile_row in range(atlas_rows):
            for pixel_row in range(24):
                row = bytearray(atlas_width)
                for tile_column in range(ATLAS_COLUMNS):
                    tile_id = tile_row * ATLAS_COLUMNS + tile_column
                    if tile_id >= len(unique_tiles):
                        break
                    tile = unique_tiles[tile_id]
                    source_start = pixel_row * 24
                    start = tile_column * 24
                    row[start:start + 24] = tile[source_start:source_start + 24].translate(translation)
                yield row

    tiles_path = output_dir / "level1_tiles.png"
    write_indexed_png(tiles_path, atlas_width, atlas_height, atlas_scanlines(), output_palette)

    print(
        f"Converted {level_path.name}: {map_width_screens}x{map_height_screens} screens, "
        f"{map_width}x{map_height} map cells, {len(unique_tiles)} unique tiles"
    )
    print(f"Wrote {map_path} ({pixel_width}x{pixel_height}) and {tiles_path}")


def main():
    repository = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--level",
        type=Path,
        default=repository / "reference_python/conversion/olddata/elek.ggc",
        help="Original level .ggc file",
    )
    parser.add_argument(
        "--sprites-dir",
        type=Path,
        default=repository / "reference_python/conversion/olddata",
        help="Directory containing the original .ggs sprite sets",
    )
    parser.add_argument(
        "--palette-script",
        type=Path,
        default=repository / "reference_python/conversion/convert_sprites.py",
        help="PyElectroMan script containing the original VGA palette",
    )
    parser.add_argument(
        "--output-dir",
        type=Path,
        default=repository / "res/gfx",
        help="Directory for generated SGDK resources",
    )
    args = parser.parse_args()
    convert(args.level, args.sprites_dir, args.palette_script, args.output_dir)


if __name__ == "__main__":
    main()
