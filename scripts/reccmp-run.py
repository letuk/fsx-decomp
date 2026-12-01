"""Run a reccmp tool with the compatibility fixes this project needs.

Usage: python scripts/reccmp-run.py <tool> [tool arguments]
Example: python scripts/reccmp-run.py reccmp --target SIM1

<tool> is the reccmp console script name without the "reccmp-" prefix
(reccmp, datacmp, vtable, stackcmp, roadmap, aggregate, verexp, ...).

Fixes applied before the tool starts:
- PEImage.exports: reccmp reads the export name table as if every exported function had a
  name. FSX modules mostly export by ordinal only (NONAME), so the name table is shorter
  than the address table and reccmp reads past it. The replacement walks the name pointer
  and ordinal tables as the PE format defines them and returns only named exports.
"""
import importlib
import struct
import sys
from functools import cached_property

from reccmp.formats import pe

TOOLS = {
    'aggregate': 'reccmp.tools.aggregate',
    'cvdump': 'reccmp.tools.cvdump',
    'datacmp': 'reccmp.tools.datacmp',
    'decomplint': 'reccmp.tools.decomplint',
    'ghidra-import': 'reccmp.ghidra.ghidra_import',
    'project': 'reccmp.tools.project',
    'reccmp': 'reccmp.tools.asmcmp',
    'roadmap': 'reccmp.tools.roadmap',
    'stackcmp': 'reccmp.tools.stackcmp',
    'verexp': 'reccmp.tools.verexp',
    'vtable': 'reccmp.tools.vtable',
}


def named_exports(self: pe.PEImage) -> list[tuple[int, bytes]]:
    """Return (virtual address, name) for every export that has a name."""
    directory = self.get_data_directory_region(pe.PEDataDirectoryItemType.EXPORT_TABLE)
    if not directory:
        return []
    table = pe.ExportDirectoryTable(
        *struct.unpack('<2L2H7L', self.read(directory.virtual_address, 40)))
    count = table.number_of_name_pointers
    if count == 0:
        return []
    base = self.imagebase
    functions = [rva for rva, in struct.iter_unpack(
        '<L', self.read(base + table.export_address_table_rva, 4 * table.address_table_entries))]
    names = [rva for rva, in struct.iter_unpack(
        '<L', self.read(base + table.name_pointer_rva, 4 * count))]
    ordinals = [index for index, in struct.iter_unpack(
        '<H', self.read(base + table.ordinal_table_rva, 2 * count))]
    return [(base + functions[index], self.read_string(base + name))
            for name, index in zip(names, ordinals)]


def apply_fixes() -> None:
    fixed = cached_property(named_exports)
    fixed.__set_name__(pe.PEImage, 'exports')
    pe.PEImage.exports = fixed


def main() -> int:
    if len(sys.argv) < 2 or sys.argv[1] not in TOOLS:
        print(__doc__)
        return 2
    tool = sys.argv.pop(1)
    sys.argv[0] = f'reccmp-{tool}'
    apply_fixes()
    return importlib.import_module(TOOLS[tool]).main()


if __name__ == '__main__':
    sys.exit(main())
