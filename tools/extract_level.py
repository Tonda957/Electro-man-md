#!/usr/bin/env python3
"""Convert the original Electro Man Level 1 assets into SGDK PNG resources."""

import argparse
import ast
import colorsys
from collections import Counter
import math
from pathlib import Path
import struct
import zlib


SCREEN_COLUMNS = 13
SCREEN_ROWS = 8
SCREEN_PIXEL_WIDTH = 320
SCREEN_PIXEL_HEIGHT = 224
SCREEN_OFFSET_X = 8
SCREEN_OFFSET_Y = 16
SCREEN_COUNT = 256
SPRITES_PER_SET = 64
SPRITE_PIXELS = 24 * 24
SPRITE_RECORD_SIZE = 8 + 288 + 48 + 32 + 32 + 32 + 48
ATLAS_COLUMNS = 16
ROBOT_DETAIL_VGA_INDICES = (15, 78, 39, 136, 140)
HERO_ANIMATIONS = (
    ((0, 1), (36, 42), (37, 43), (38, 44), (39, 45), (40, 46), (41, 47)),
    ((2, 3),),
    tuple((4, frame) for frame in range(5, 15)),
    tuple((15, frame) for frame in range(16, 26)),
    ((4, 8),),
    ((15, 19),),
    ((0, 1),),
    ((2, 3),),
)
WEAPON_SHOT_ANIMATIONS = (
    (tuple(range(8, 16)), tuple(range(8, 16))),
    (tuple(range(16, 20)), tuple(range(20, 24))),
    (tuple(range(24, 27)), tuple(range(28, 31))),
    ((32, 33), (34, 35)),
)


def sega_color(color):
    return tuple((component // 32) * 32 for component in color)


def is_accent_color(color):
    red, green, blue = color
    maximum = max(color)
    if maximum == 0 or maximum < 112 or (maximum - min(color)) / maximum < 0.6:
        return False

    hue = colorsys.rgb_to_hsv(red / 255, green / 255, blue / 255)[0] * 360
    if hue < 70:
        return maximum >= 176
    if 78 <= hue <= 155:
        return maximum >= 112
    if 160 <= hue <= 190:
        return maximum >= 160
    return 260 <= hue <= 330 and maximum >= 128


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


def read_sprite_metadata(path):
    data = path.read_bytes()
    status_start = 32 + 16 + 32 + 16
    status_table = data[status_start:status_start + 512]
    bbox_table = data[status_start + 512:status_start + 512 + 256]
    if len(status_table) != 512 or len(bbox_table) != 256:
        raise ValueError(f"Sprite metadata is truncated: {path}")

    return [
        (
            status_table[index * 8],
            status_table[index * 8 + 1] & 0x1F,
            status_table[index * 8 + 2],
            status_table[index * 8 + 3],
            tuple(bbox_table[index * 4 + offset] & 0x7F for offset in range(4)),
        )
        for index in range(SPRITES_PER_SET)
    ]


def find_teleport_target(teleports, screen, x, y):
    for row_offset in range(17):
        target_screen = (screen - row_offset * 16) % SCREEN_COUNT
        y_limit = y if row_offset == 0 else SCREEN_ROWS
        candidates = [
            obj for obj in teleports
            if obj[1] == target_screen and obj[2] == x
            and 0 < obj[3] < y_limit
            and (obj[1], obj[2], obj[3]) != (screen, x, y)
        ]
        if candidates:
            candidate = max(candidates, key=lambda obj: obj[3])
            return target_screen, candidate[2], candidate[3]
    return 0xFF, 0xFF, 0xFF


def create_level_objects(level_path, sprites_dir, source_palette, output_dir):
    names, _, screens = read_level(level_path)
    sprite_sets = [read_sprite_set(sprites_dir / f"{name}.ggs") for name in names]
    metadata = []
    for name in names:
        metadata.extend(read_sprite_metadata(sprites_dir / f"{name}.ggs"))
    weapon_sprites = read_sprite_set(sprites_dir / "weapons.ggs")

    objects = []
    seen_objects = set()

    def add_object(object_type, screen, x, y, sprite_id):
        obj = (object_type, screen, x, y, sprite_id)
        object_key = obj[:4]
        if object_key not in seen_objects:
            objects.append(obj)
            seen_objects.add(object_key)

    for screen_number, planes in enumerate(screens):
        if planes is None:
            continue
        for layer in planes:
            if layer is None:
                continue
            for cell, sprite_id in enumerate(layer):
                if sprite_id == 0:
                    continue
                flags, action, param, touch, _ = metadata[sprite_id]
                if not (flags & 0x80) or (flags == 0x80 and action == 0):
                    continue
                if action == 13:
                    add_object(2, screen_number, cell % SCREEN_COLUMNS,
                               cell // SCREEN_COLUMNS, sprite_id)
                    if param == 1:
                        last_frame = sprite_id
                        while last_frame < len(metadata) - 1:
                            if metadata[last_frame][0] & 0x02:
                                break
                            last_frame += 1
                        extra_sprite = last_frame + 1
                        if extra_sprite >= len(metadata):
                            raise ValueError(
                                f"Teleport sprite {sprite_id} has no extra frame"
                            )
                        if cell // SCREEN_COLUMNS == 0:
                            raise ValueError(
                                f"Teleport sprite {sprite_id} has no room above"
                            )
                        add_object(
                            0,
                            screen_number,
                            cell % SCREEN_COLUMNS,
                            cell // SCREEN_COLUMNS - 1,
                            extra_sprite,
                        )
                elif action == 15:
                    add_object(6, screen_number, cell % SCREEN_COLUMNS,
                               cell // SCREEN_COLUMNS, sprite_id)
                elif touch == 1:
                    add_object(1, screen_number, cell % SCREEN_COLUMNS,
                               cell // SCREEN_COLUMNS, sprite_id)
                elif flags & 0x40 and touch == 5:
                    add_object(5, screen_number, cell % SCREEN_COLUMNS,
                               cell // SCREEN_COLUMNS, sprite_id)

    if not objects:
        raise ValueError(f"No teleports, disks, or exits found in {level_path}")
    if len(objects) > 255:
        raise ValueError(f"Too many interactive objects in {level_path}")
    disk_count = sum(obj[0] == 5 for obj in objects)
    if disk_count != 3:
        raise ValueError(
            f"Expected 3 disks in {level_path}, found {disk_count}"
        )
    room_counts = Counter(obj[1] for obj in objects)
    if max(room_counts.values()) > 32:
        raise ValueError(f"Too many interactive objects in one room: {level_path}")

    teleports = [obj for obj in objects if obj[0] == 2]
    records = []
    for touch, screen, x, y, sprite_id in objects:
        target = (0xFF, 0xFF, 0xFF)
        if touch == 2:
            target = find_teleport_target(teleports, screen, x, y)

        records.append((touch, screen, x, y, sprite_id, *target))

    battery_ids = sorted({obj[4] for obj in objects if obj[0] == 1})
    sprite_ids = sorted({obj[4] for obj in objects if obj[0] != 1})
    histogram = Counter()
    for sprite_id in sprite_ids + battery_ids:
        sprite = sprite_sets[sprite_id // SPRITES_PER_SET][sprite_id % SPRITES_PER_SET]
        if sprite is None:
            raise ValueError(f"Interactive object references missing sprite {sprite_id}")
        histogram.update(color for color in sprite if color)

    info_sprites = read_sprite_set(sprites_dir / "info.ggs")
    disk_sprite = info_sprites[3]
    led_sprite = info_sprites[4]
    if disk_sprite is None or led_sprite is None:
        raise ValueError("Original HUD indicator sprites are incomplete")
    led_regions = ((0, 0), (8, 0), (16, 0), (0, 8), (8, 8))
    for x, y in led_regions:
        histogram.update(
            led_sprite[(y + row) * 24 + x + column]
            for row in range(8)
            for column in range(8)
            if led_sprite[(y + row) * 24 + x + column]
        )
    histogram.update(
        disk_sprite[row * 24 + column]
        for row in range(8)
        for column in range(9)
        if disk_sprite[row * 24 + column]
    )

    for animation in WEAPON_SHOT_ANIMATIONS:
        for frames in animation:
            for sprite_id in frames:
                sprite = weapon_sprites[sprite_id]
                if sprite is None:
                    raise ValueError(f"Weapon sprite {sprite_id} is missing")
                histogram.update(color for color in sprite if color)

    colors = make_palette(source_palette, histogram)
    translation = make_translation(source_palette, colors)
    palette = [(0, 0, 0)] + colors
    object_frames = {
        sprite_id: frame for frame, sprite_id in enumerate(sprite_ids)
    }
    battery_frames = {
        sprite_id: frame for frame, sprite_id in enumerate(battery_ids)
    }
    object_frames.update(battery_frames)

    def object_rows():
        for y in range(24):
            row = bytearray(len(sprite_ids) * 24)
            for frame, sprite_id in enumerate(sprite_ids):
                sprite = sprite_sets[sprite_id // SPRITES_PER_SET][sprite_id % SPRITES_PER_SET]
                for x in range(24):
                    color = sprite[y * 24 + x]
                    row[frame * 24 + x] = translation[color] if color else 0
            yield row

    object_path = output_dir / "level1_objects.png"
    palette_path = output_dir / "level1_objects_pal3.png"
    battery_path = output_dir / "level1_batteries.png"
    data_path = output_dir / "level1_objects.bin"
    battery_sprites = [
        sprite_sets[sprite_id // SPRITES_PER_SET][sprite_id % SPRITES_PER_SET]
        for sprite_id in battery_ids
    ]
    write_indexed_png(
        object_path, len(sprite_ids) * 24, 24, object_rows(), palette
    )
    write_indexed_png(palette_path, 16, 1, [range(16)], palette)
    write_indexed_png(
        battery_path,
        len(battery_ids) * 24,
        24,
        (
            bytes(translation[color] if color else 0
                  for sprite in battery_sprites
                  for color in sprite[y * 24:(y + 1) * 24])
            for y in range(24)
        ),
        palette,
    )
    hud_led_path = output_dir / "hud_leds.png"
    write_indexed_png(
        hud_led_path,
        len(led_regions) * 8,
        8,
        (
            bytes(
                translation[led_sprite[(region_y + y) * 24 + region_x + x]]
                if led_sprite[(region_y + y) * 24 + region_x + x]
                else 0
                for region_x, region_y in led_regions
                for x in range(8)
            )
            for y in range(8)
        ),
        palette,
    )
    hud_disk_path = output_dir / "hud_disk.png"
    write_indexed_png(
        hud_disk_path,
        16,
        8,
        (
            bytes(
                translation[disk_sprite[y * 24 + x]]
                if x < 9 and disk_sprite[y * 24 + x]
                else 0
                for x in range(16)
            )
            for y in range(8)
        ),
        palette,
    )
    data_path.write_bytes(
        struct.pack("<H", len(records))
        + b"".join(
            struct.pack(
                "<8B",
                *record[:4],
                object_frames[record[4]],
                *record[5:],
            )
            for record in records
        )
    )
    weapon_paths = create_weapon_assets(
        sprites_dir, translation, palette, output_dir
    )
    return (
        object_path,
        palette_path,
        battery_path,
        data_path,
        object_frames,
        weapon_paths,
        hud_led_path,
        hud_disk_path,
    )


def create_weapon_assets(sprites_dir, translation, palette, output_dir):
    weapon_sprites = read_sprite_set(sprites_dir / "weapons.ggs")
    frame_count = max(
        len(frames)
        for animation in WEAPON_SHOT_ANIMATIONS
        for frames in animation
    )
    rows = []
    for animation in WEAPON_SHOT_ANIMATIONS:
        for frames in animation:
            for y in range(24):
                row = bytearray(frame_count * 24)
                for frame, sprite_id in enumerate(frames):
                    sprite = weapon_sprites[sprite_id]
                    if sprite is None:
                        raise ValueError(f"Weapon sprite {sprite_id} is missing")
                    for x, color in enumerate(sprite[y * 24:(y + 1) * 24]):
                        row[frame * 24 + x] = translation[color] if color else 0
                rows.append(row)

    path = output_dir / "weapon_shots.png"
    write_indexed_png(path, frame_count * 24, len(rows), rows, palette)
    return path


def create_hero_assets(sprites_dir, source_palette, output_dir):
    hero_sprites = read_sprite_set(sprites_dir / "hero.ggs")
    histogram = Counter()
    for animation in HERO_ANIMATIONS:
        for top, bottom in animation:
            for sprite_id in (top, bottom):
                sprite = hero_sprites[sprite_id]
                if sprite is None:
                    raise ValueError(f"Hero animation references missing sprite {sprite_id}")
                histogram.update(color for color in sprite if color)

    blue_white_palette = []
    for red, green, blue in source_palette:
        brightness = (red + green + blue) // 3
        if max(red, green, blue) - min(red, green, blue) <= 8 and 0 < brightness < 192:
            if brightness < 32:
                blue_white_palette.append((0, 0, 32))
            elif brightness < 80:
                blue_white_palette.append((0, 0, 64))
            elif brightness < 112:
                blue_white_palette.append((0, 0, 96))
            elif brightness < 144:
                blue_white_palette.append((0, 32, 128))
            else:
                blue_white_palette.append((0, 64, 160))
        else:
            blue_white_palette.append((red, green, blue))

    hero_colors = make_palette(blue_white_palette, histogram)
    translation = make_translation(blue_white_palette, hero_colors)
    palette = [(0, 0, 0)] + hero_colors
    frame_count = max(len(animation) for animation in HERO_ANIMATIONS)
    rows = []

    for animation in HERO_ANIMATIONS:
        for y in range(48):
            row = bytearray(frame_count * 24)
            for frame_index, (top, bottom) in enumerate(animation):
                sprite_id = top if y < 24 else bottom
                source_y = y % 24
                sprite = hero_sprites[sprite_id]
                for x in range(24):
                    source_color = sprite[source_y * 24 + x]
                    row[frame_index * 24 + x] = translation[source_color]
            rows.append(row)

    hero_path = output_dir / "jacek.png"
    write_indexed_png(hero_path, frame_count * 24, len(HERO_ANIMATIONS) * 48, rows, palette)
    palette_path = output_dir / "jacek_pal1.png"
    write_indexed_png(palette_path, 16, 1, [range(16)], palette)

    return hero_path, palette_path


def create_collision_map(level_path, sprites_dir, output_dir):
    names, _, screens = read_level(level_path)
    metadata = []
    for name in names:
        metadata.extend(read_sprite_metadata(sprites_dir / f"{name}.ggs"))

    active_screens = [index for index, screen in enumerate(screens) if screen is not None]
    map_width = (max(index % 16 for index in active_screens) + 1) * SCREEN_COLUMNS
    map_height = (max(index // 16 for index in active_screens) + 1) * SCREEN_ROWS
    grid = bytearray(map_width * map_height * 2)
    shapes = []
    shape_ids = {}
    solid_placements = 0

    for screen_number, planes in enumerate(screens):
        if planes is None:
            continue
        screen_x = (screen_number % 16) * SCREEN_COLUMNS
        screen_y = (screen_number // 16) * SCREEN_ROWS
        for cell in range(SCREEN_COLUMNS * SCREEN_ROWS):
            cell_shapes = []
            for plane in planes:
                if plane is None:
                    continue
                sprite_id = plane[cell]
                if sprite_id == 0:
                    continue
                flags, action, _, _, bbox = metadata[sprite_id]
                if flags != 0x80 or action != 0:
                    continue
                left, right, top, bottom = bbox
                if left >= right or top >= bottom:
                    continue
                shape_id = shape_ids.get(bbox)
                if shape_id is None:
                    shape_id = len(shapes) + 1
                    if shape_id > 255:
                        raise ValueError("Too many distinct Level 1 collision shapes")
                    shape_ids[bbox] = shape_id
                    shapes.append(bbox)
                if shape_id not in cell_shapes:
                    cell_shapes.append(shape_id)
                    solid_placements += 1

            if len(cell_shapes) > 2:
                raise ValueError(
                    f"More than two collision shapes in screen {screen_number}, "
                    f"cell {cell}"
                )
            map_x = screen_x + cell % SCREEN_COLUMNS
            map_y = screen_y + cell // SCREEN_COLUMNS
            offset = (map_y * map_width + map_x) * 2
            for index, shape_id in enumerate(cell_shapes):
                grid[offset + index] = shape_id

    if solid_placements == 0:
        raise ValueError(f"No solid collision tiles found in {level_path}")

    header = struct.pack("<HHH", map_width, map_height, len(shapes))
    shape_data = bytes(component for shape in shapes for component in shape)
    collision_path = output_dir / "level1_collision.bin"
    collision_path.write_bytes(header + shape_data + grid)
    return collision_path


def make_palette(source_palette, histogram, required_indices=()):
    color_counts = Counter()
    for index, count in histogram.items():
        if index != 0 and count:
            color_counts[sega_color(source_palette[index])] += count
    if not color_counts:
        return [(0, 0, 0)] * 15

    colors = list(color_counts)
    selected = []
    for source_index in required_indices:
        color = sega_color(source_palette[source_index])
        if color_counts[color] and color not in selected:
            selected.append(color)
    if not selected:
        selected.append(max(colors, key=color_counts.get))

    def distance(first, second):
        return sum((first[channel] - second[channel]) ** 2 for channel in range(3))

    while len(selected) < min(15, len(colors)):
        candidate = max(
            (color for color in colors if color not in selected),
            key=lambda color: sum(
                count * max(
                    0,
                    min(distance(source, chosen) for chosen in selected)
                    - distance(source, color),
                )
                for source, count in color_counts.items()
            ),
        )
        selected.append(candidate)

    while len(selected) < 15:
        selected.append(selected[-1])
    return selected


def palette_error(source_palette, histogram, colors):
    error = 0
    for source_index, count in histogram.items():
        if source_index == 0:
            continue
        rgb = source_palette[source_index]
        error += count * min(
            sum((rgb[channel] - color[channel]) ** 2 for channel in range(3))
            for color in colors
        )
    return error


def make_translation(source_palette, colors):
    translated = bytearray(256)
    for source_index in range(1, 256):
        rgb = source_palette[source_index]
        translated[source_index] = min(
            range(len(colors)),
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


def write_indexed_png(path, width, height, rows, palette):
    with path.open("wb") as output:
        output.write(b"\x89PNG\r\n\x1a\n")
        write_chunk(
            output,
            b"IHDR",
            struct.pack(">IIBBBBB", width, height, 8, 3, 0, 0, 0),
        )
        write_chunk(output, b"PLTE", bytes(component for color in palette for component in color))
        write_chunk(output, b"tRNS", b"\x00")
        compressor = zlib.compressobj(9)
        for row in rows:
            compressed = compressor.compress(b"\x00" + bytes(row))
            if compressed:
                write_chunk(output, b"IDAT", compressed)
        compressed = compressor.flush()
        if compressed:
            write_chunk(output, b"IDAT", compressed)
        write_chunk(output, b"IEND", b"")


def read_indexed_bmp(path):
    data = path.read_bytes()
    if data[:2] != b"BM" or len(data) < 54:
        raise ValueError(f"Not a supported Windows bitmap: {path}")

    pixel_offset = struct.unpack_from("<I", data, 10)[0]
    header_size = struct.unpack_from("<I", data, 14)[0]
    if header_size < 40:
        raise ValueError(f"Unsupported bitmap header in {path}")

    width, signed_height = struct.unpack_from("<ii", data, 18)
    planes, bit_count = struct.unpack_from("<HH", data, 26)
    compression = struct.unpack_from("<I", data, 30)[0]
    colors_used = struct.unpack_from("<I", data, 46)[0]
    if width <= 0 or signed_height == 0 or planes != 1 \
            or bit_count != 8 or compression != 0:
        raise ValueError(f"Expected an uncompressed 8-bit bitmap: {path}")

    height = abs(signed_height)
    palette_count = colors_used or 256
    palette_offset = 14 + header_size
    palette = [(0, 0, 0)] * 256
    for index in range(palette_count):
        offset = palette_offset + index * 4
        if offset + 4 > len(data):
            raise ValueError(f"Truncated bitmap palette: {path}")
        blue, green, red = data[offset:offset + 3]
        palette[index] = (red, green, blue)

    row_stride = (width + 3) & ~3
    rows = []
    for row_index in range(height):
        source_y = height - row_index - 1 if signed_height > 0 else row_index
        start = pixel_offset + source_y * row_stride
        end = start + width
        if end > len(data):
            raise ValueError(f"Truncated bitmap pixels: {path}")
        rows.append(data[start:end])
    return width, height, palette, rows


def make_rgb_palette(color_counts):
    colors = list(color_counts)
    if not colors:
        return [(0, 0, 0)] * 15

    selected = [max(colors, key=color_counts.get)]

    def distance(first, second):
        return sum((first[channel] - second[channel]) ** 2 for channel in range(3))

    while len(selected) < min(15, len(colors)):
        candidate = max(
            (color for color in colors if color not in selected),
            key=lambda color: sum(
                count * max(
                    0,
                    min(distance(source, chosen) for chosen in selected)
                    - distance(source, color),
                )
                for source, count in color_counts.items()
            ),
        )
        selected.append(candidate)

    while len(selected) < 15:
        selected.append(selected[-1])
    return selected


def nearest_palette_index(color, palette):
    return min(
        range(len(palette)),
        key=lambda index: sum(
            (color[channel] - palette[index][channel]) ** 2
            for channel in range(3)
        ),
    )


def create_intro_assets(data_dir, sprites_dir, source_palette, output_dir):
    title_images = [
        read_indexed_bmp(data_dir / "tit1.bmp"),
        read_indexed_bmp(data_dir / "tit2.bmp"),
    ]
    title_color_counts = Counter()
    for width, height, bmp_palette, rows in title_images:
        if (width, height) != (320, 200):
            raise ValueError("Original title bitmaps must be 320x200")
        for row in rows:
            title_color_counts.update(
                sega_color(bmp_palette[index]) for index in row
            )

    title_colors = make_rgb_palette(title_color_counts)
    title_palette = [(0, 0, 0)] + title_colors
    title_paths = []
    for title_index, (_, height, bmp_palette, rows) in enumerate(title_images, 1):
        color_translation = bytes(
            nearest_palette_index(color, title_palette)
            for color in bmp_palette
        )
        output_rows = [bytes(320) for _ in range((224 - height) // 2)]
        output_rows.extend(
            bytes(color_translation[index] for index in row)
            for row in rows
        )
        output_rows.extend(
            bytes(320) for _ in range(224 - len(output_rows))
        )
        title_path = output_dir / f"title{title_index}.png"
        write_indexed_png(
            title_path, 320, 224, output_rows, title_palette
        )
        title_paths.append(title_path)

    info_sprites = read_sprite_set(sprites_dir / "info.ggs")
    frame_ids = (12, 13, 14, 15)
    if any(info_sprites[index] is None for index in frame_ids):
        raise ValueError("Original loading animation sprites are incomplete")

    loading_histogram = Counter(
        color
        for frame in frame_ids
        for color in info_sprites[frame]
        if color
    )
    loading_colors = make_palette(source_palette, loading_histogram)
    loading_palette = [(0, 0, 0)] + loading_colors
    loading_translation = make_translation(source_palette, loading_colors)

    def translated_sprite(sprite):
        return bytes(
            loading_translation[color] if color else 0 for color in sprite
        )

    loading_sprite_path = output_dir / "loading_sprites.png"
    sprite_rows = []
    for y in range(24):
        row = bytearray(24 * len(frame_ids))
        for frame, sprite_id in enumerate(frame_ids):
            sprite = translated_sprite(info_sprites[sprite_id])
            row[frame * 24:(frame + 1) * 24] = \
                sprite[y * 24:(y + 1) * 24]
        sprite_rows.append(row)
    write_indexed_png(
        loading_sprite_path, 24 * len(frame_ids), 24,
        sprite_rows, loading_palette
    )

    loading_row = bytearray(320 * 24)

    def draw_loading_sprite(sprite_id, x):
        sprite = translated_sprite(info_sprites[sprite_id])
        for y in range(24):
            for sprite_x in range(24):
                target_x = x + sprite_x
                color = sprite[y * 24 + sprite_x]
                if 0 <= target_x < 320 and color:
                    loading_row[y * 320 + target_x] = \
                        color

    for x in range(24, 14 * 24, 24):
        draw_loading_sprite(15, x)
    draw_loading_sprite(14, 13 * 24 - 6)

    loading_row_path = output_dir / "loading_row.png"
    write_indexed_png(
        loading_row_path, 320, 24,
        (
            loading_row[y * 320:(y + 1) * 320]
            for y in range(24)
        ),
        loading_palette,
    )
    loading_palette_path = output_dir / "loading_palette.png"
    write_indexed_png(
        loading_palette_path, 16, 1, [range(16)], loading_palette
    )
    return (
        title_paths,
        loading_row_path,
        loading_sprite_path,
        loading_palette_path,
    )


def convert(level_path, sprites_dir, palette_script, output_dir, data_dir):
    names, _, screens = read_level(level_path)
    sprite_sets = [
        read_sprite_set(sprites_dir / f"{name}.ggs") for name in names
    ]
    sprites = sprite_sets[0] + sprite_sets[1]
    source_palette = read_palette(palette_script)
    output_dir.mkdir(parents=True, exist_ok=True)
    (
        object_path,
        object_palette_path,
        battery_path,
        object_data_path,
        object_frames,
        weapon_paths,
        hud_led_path,
        hud_disk_path,
    ) = create_level_objects(level_path, sprites_dir, source_palette, output_dir)
    intro_paths = create_intro_assets(
        data_dir, sprites_dir, source_palette, output_dir
    )

    active_screens = [index for index, screen in enumerate(screens) if screen is not None]
    if not active_screens:
        raise ValueError(f"No active screens in {level_path}")
    map_width_screens = max(index % 16 for index in active_screens) + 1
    map_height_screens = max(index // 16 for index in active_screens) + 1
    map_width = map_width_screens * SCREEN_COLUMNS
    map_height = map_height_screens * SCREEN_ROWS
    pixel_width = map_width_screens * SCREEN_PIXEL_WIDTH
    pixel_height = map_height_screens * SCREEN_PIXEL_HEIGHT
    map_tile_ids = [0] * (map_width * map_height)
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
                    if sprite_id in object_frames:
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
            map_tile_ids[map_y * map_width + map_x] = tile_id

    tile_color_histograms = []
    tile_groups = []
    tile_usage = Counter(map_tile_ids)
    for tile in unique_tiles:
        groups = []
        histograms = []
        for tile_y in range(0, 24, 8):
            for tile_x in range(0, 24, 8):
                histogram = Counter(
                    tile[(tile_y + row) * 24 + tile_x + column]
                    for row in range(8)
                    for column in range(8)
                    if tile[(tile_y + row) * 24 + tile_x + column]
                )
                group = 2 if any(
                    is_accent_color(source_palette[color]) for color in histogram
                ) else 0
                groups.append(group)
                histograms.append(histogram)
        tile_groups.append(groups)
        tile_color_histograms.append(histograms)

    def build_palettes(groups_by_tile):
        palette_histograms = {0: Counter(), 2: Counter()}
        for tile_id, histograms in enumerate(tile_color_histograms):
            for group, histogram in zip(groups_by_tile[tile_id], histograms):
                for color, count in histogram.items():
                    palette_histograms[group][color] += count * tile_usage[tile_id]
        return {
            group: make_palette(
                source_palette,
                histogram,
                required_indices=ROBOT_DETAIL_VGA_INDICES if group == 2 else (),
            )
            for group, histogram in palette_histograms.items()
        }

    for _ in range(6):
        palettes = build_palettes(tile_groups)
        updated_groups = []
        for histograms in tile_color_histograms:
            groups = []
            for histogram in histograms:
                if not histogram:
                    groups.append(0)
                    continue
                errors = {
                    group: palette_error(source_palette, histogram, palettes[group])
                    for group in (0, 2)
                }
                groups.append(min(errors, key=errors.get))
            updated_groups.append(groups)
        if updated_groups == tile_groups:
            break
        tile_groups = updated_groups

    palettes = build_palettes(tile_groups)
    translations = {
        group: make_translation(source_palette, palette)
        for group, palette in palettes.items()
    }
    palette0 = [(0, 0, 0)] + palettes[0]
    palette2 = [(0, 0, 0)] + palettes[2]
    png_palette = palette0 + [(0, 0, 0)] * 16 + palette2 + [(0, 0, 0)] * 16

    indexed_tiles = []
    for tile_index, (tile, groups) in enumerate(zip(unique_tiles, tile_groups)):
        indexed = bytearray(SPRITE_PIXELS)
        if tile_index == 0:
            indexed[:] = bytes([1]) * SPRITE_PIXELS
        else:
            for tile_y in range(0, 24, 8):
                for tile_x in range(0, 24, 8):
                    group = groups[(tile_y // 8) * 3 + tile_x // 8]
                    translation = translations[group]
                    for row in range(8):
                        for column in range(8):
                            offset = (tile_y + row) * 24 + tile_x + column
                            indexed[offset] = group * 16 + translation[tile[offset]]
        indexed_tiles.append(bytes(indexed))

    map_path = output_dir / "level1_map.png"

    def map_scanlines():
        for pixel_y in range(pixel_height):
            row = bytearray(pixel_width)
            room_y = pixel_y // SCREEN_PIXEL_HEIGHT
            local_y = pixel_y % SCREEN_PIXEL_HEIGHT - SCREEN_OFFSET_Y
            if 0 <= local_y < SCREEN_ROWS * 24:
                cell_y = room_y * SCREEN_ROWS + local_y // 24
                tile_y = (local_y % 24) * 24
                for room_x in range(map_width_screens):
                    screen_start = room_x * SCREEN_PIXEL_WIDTH + SCREEN_OFFSET_X
                    for cell_x in range(SCREEN_COLUMNS):
                        map_x = room_x * SCREEN_COLUMNS + cell_x
                        tile_id = map_tile_ids[cell_y * map_width + map_x]
                        tile = indexed_tiles[tile_id]
                        start = screen_start + cell_x * 24
                        row[start:start + 24] = tile[tile_y:tile_y + 24]
            yield row

    write_indexed_png(map_path, pixel_width, pixel_height, map_scanlines(), png_palette)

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
                    tile = indexed_tiles[tile_id]
                    start = tile_column * 24
                    source_start = pixel_row * 24
                    row[start:start + 24] = tile[source_start:source_start + 24]
                yield row

    tiles_path = output_dir / "level1_tiles.png"
    write_indexed_png(tiles_path, atlas_width, atlas_height, atlas_scanlines(), png_palette)

    palette0_path = output_dir / "level1_pal0.png"
    palette2_path = output_dir / "level1_pal2.png"
    write_indexed_png(palette0_path, 16, 1, [range(16)], palette0)
    write_indexed_png(palette2_path, 16, 1, [range(16)], palette2)
    hero_path, hero_palette_path = create_hero_assets(
        sprites_dir, source_palette, output_dir
    )
    collision_path = create_collision_map(level_path, sprites_dir, output_dir)

    print(
        f"Converted {level_path.name}: {map_width_screens}x{map_height_screens} screens, "
        f"{map_width}x{map_height} map cells, {len(unique_tiles)} unique tiles"
    )
    print(f"Wrote {map_path} ({pixel_width}x{pixel_height}) and {tiles_path}")
    for group, palette in ((0, palette0), (2, palette2)):
        colors = " ".join(
            f"{index}=#{color[0]:02X}{color[1]:02X}{color[2]:02X}"
            for index, color in enumerate(palette)
        )
        print(f"PAL{group}: {colors}")
    print(f"Wrote {hero_path} and {hero_palette_path}")
    print(f"Wrote {intro_paths}")
    print(f"Wrote {collision_path} ({collision_path.stat().st_size} bytes)")
    print(
        f"Wrote {object_path}, {object_palette_path}, {battery_path}, "
        f"{object_data_path}, {hud_led_path}, {hud_disk_path}"
    )
    print(f"Wrote {weapon_paths}")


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
    parser.add_argument(
        "--data-dir",
        type=Path,
        default=repository / "reference_python/data",
        help="Directory containing the original title bitmaps",
    )
    args = parser.parse_args()
    convert(
        args.level,
        args.sprites_dir,
        args.palette_script,
        args.output_dir,
        args.data_dir,
    )


if __name__ == "__main__":
    main()
