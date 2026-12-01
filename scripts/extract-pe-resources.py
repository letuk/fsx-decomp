"""Extract the resources of a PE image into files that a resource script can include.

Icon and cursor groups are written as .ico/.cur files rebuilt from the group
directory and its images, so `ICON` and `CURSOR` statements recompile them.
Every other resource is written unchanged. File names:

    <TYPE>_<name>_<language>.<ext>

for example GROUP_ICON_101_1033.ico, DATA___GDF_XML_1033.bin or
MANIFEST_1_1033.manifest. Types given with --skip are not written.

Usage: extract-pe-resources.py <image> <output directory> [--skip TYPE ...] [--stamp FILE]
"""
import argparse
import os
import struct

TYPE_NAMES = {1: 'CURSOR', 2: 'BITMAP', 3: 'ICON', 4: 'MENU', 5: 'DIALOG', 6: 'STRING',
              7: 'FONTDIR', 8: 'FONT', 9: 'ACCELERATOR', 10: 'RCDATA', 11: 'MESSAGETABLE',
              12: 'GROUP_CURSOR', 14: 'GROUP_ICON', 16: 'VERSION', 17: 'DLGINCLUDE',
              19: 'PLUGPLAY', 20: 'VXD', 21: 'ANICURSOR', 22: 'ANIICON', 23: 'HTML',
              24: 'MANIFEST'}
EXTENSIONS = {'MANIFEST': '.manifest', 'GROUP_ICON': '.ico', 'GROUP_CURSOR': '.cur'}


class Image:
    def __init__(self, path):
        self.data = open(path, 'rb').read()
        pe = struct.unpack_from('<I', self.data, 60)[0]
        count = struct.unpack_from('<H', self.data, pe + 6)[0]
        optional_size = struct.unpack_from('<H', self.data, pe + 20)[0]
        optional = pe + 24
        self.sections = []
        for i in range(count):
            header = optional + optional_size + 40 * i
            virtual_size, rva, raw_size, raw_offset = struct.unpack_from('<IIII', self.data, header + 8)
            self.sections.append((rva, max(virtual_size, raw_size), raw_offset))
        self.resource_rva = struct.unpack_from('<I', self.data, optional + 96 + 2 * 8)[0]

    def read(self, rva, size):
        for start, length, raw in self.sections:
            if start <= rva < start + length:
                offset = raw + rva - start
                return self.data[offset:offset + size]
        raise ValueError(f'RVA {rva:#x} is not mapped')


def resources(image):
    """Yield (type, name, language, data) for every resource leaf."""
    root = image.resource_rva

    def entry_name(value):
        if value & 0x80000000:
            offset = root + (value & 0x7fffffff)
            length = struct.unpack('<H', image.read(offset, 2))[0]
            return image.read(offset + 2, 2 * length).decode('utf-16-le')
        return value

    def walk(offset, path):
        named, numbered = struct.unpack('<HH', image.read(root + offset + 12, 4))
        for i in range(named + numbered):
            name, target = struct.unpack('<II', image.read(root + offset + 16 + 8 * i, 8))
            key = path + [entry_name(name)]
            if target & 0x80000000:
                yield from walk(target & 0x7fffffff, key)
            else:
                data_rva, size = struct.unpack('<II', image.read(root + target, 8))
                yield key[0], key[1], key[2], image.read(data_rva, size)

    yield from walk(0, [])


def group_file(group, images, cursor):
    """Rebuild an .ico/.cur file from a group directory and its image resources."""
    reserved, kind, count = struct.unpack_from('<HHH', group, 0)
    entries, payloads = [], []
    offset = 6 + 16 * count
    for i in range(count):
        if cursor:
            width, height, planes, bit_count, size, ident = struct.unpack_from('<HHHHIH', group, 6 + 14 * i)
            data = images[ident]
            hotspot_x, hotspot_y = struct.unpack_from('<HH', data, 0)
            payload = data[4:]
            entries.append(struct.pack('<BBBBHHII', width & 0xff, (height // 2) & 0xff, 0, 0,
                                       hotspot_x, hotspot_y, len(payload), offset))
        else:
            width, height, colors, zero, planes, bit_count, size, ident = struct.unpack_from(
                '<BBBBHHIH', group, 6 + 14 * i)
            payload = images[ident]
            entries.append(struct.pack('<BBBBHHII', width, height, colors, zero, planes, bit_count,
                                       len(payload), offset))
        payloads.append(payload)
        offset += len(payload)
    return struct.pack('<HHH', reserved, kind, count) + b''.join(entries) + b''.join(payloads)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('image')
    parser.add_argument('output')
    parser.add_argument('--skip', nargs='*', default=[])
    parser.add_argument('--stamp')
    args = parser.parse_args()

    image = Image(args.image)
    os.makedirs(args.output, exist_ok=True)
    items = list(resources(image))
    icons = {(name, lang): data for kind, name, lang, data in items if kind == 3}
    cursors = {(name, lang): data for kind, name, lang, data in items if kind == 1}
    for kind, name, lang, data in items:
        type_name = TYPE_NAMES.get(kind, kind) if isinstance(kind, int) else kind
        if type_name in args.skip or type_name in ('ICON', 'CURSOR'):
            continue
        if type_name == 'GROUP_ICON':
            data = group_file(data, {k: v for (k, l), v in icons.items() if l == lang}, cursor=False)
        elif type_name == 'GROUP_CURSOR':
            data = group_file(data, {k: v for (k, l), v in cursors.items() if l == lang}, cursor=True)
        extension = EXTENSIONS.get(type_name, '.bin')
        path = os.path.join(args.output, f'{type_name}_{name}_{lang}{extension}')
        with open(path, 'wb') as out:
            out.write(data)
    if args.stamp:
        open(args.stamp, 'w').close()


if __name__ == '__main__':
    main()
