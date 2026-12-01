"""Run a reccmp tool with the compatibility fixes this project needs.

Usage: python scripts/reccmp-run.py <tool> [tool arguments]
       python scripts/reccmp-run.py reccmp --all [reccmp arguments]
Example: python scripts/reccmp-run.py reccmp --target SIM1

Run it from the build directory that holds reccmp-build.yml.

Every comparison with the reccmp tool writes an HTML report to reports/<TARGET>.html
unless --html names another file or --verbose shows a single function. --all compares
every target listed in reccmp-build.yml and writes reports/index.html linking the reports.

<tool> is the reccmp console script name without the "reccmp-" prefix
(reccmp, datacmp, vtable, stackcmp, roadmap, aggregate, verexp, ...).

Fixes applied before the tool starts:
- PEImage.exports: reccmp reads the export name table as if every exported function had a
  name. FSX modules mostly export by ordinal only (NONAME), so the name table is shorter
  than the address table and reccmp reads past it. The replacement walks the name pointer
  and ordinal tables as the PE format defines them and returns only named exports.
"""
import html
import importlib
import re
import struct
import sys
from datetime import datetime
from functools import cached_property
from pathlib import Path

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


REPORTS = Path('reports')


def build_targets() -> list[str]:
    """Target IDs listed in reccmp-build.yml in the current directory."""
    text = Path('reccmp-build.yml').read_text(encoding='utf-8')
    return re.findall(r'^  ([A-Za-z0-9_]+):\s*$', text, re.MULTILINE)


def with_report(args: list[str]) -> list[str]:
    """Add --html reports/<TARGET>.html unless the run already chose an output."""
    if '--html' in args or '--verbose' in args or '--target' not in args:
        return args
    target = args[args.index('--target') + 1]
    REPORTS.mkdir(exist_ok=True)
    return args + ['--html', str(REPORTS / f'{target}.html')]


def run_tool(tool: str, args: list[str]) -> int:
    sys.argv = [f'reccmp-{tool}'] + args
    return importlib.import_module(TOOLS[tool]).main() or 0


def write_index(results: list[tuple[str, int]]) -> None:
    rows = '\n'.join(
        f'<li><a href="{html.escape(target)}.html">{html.escape(target)}</a>'
        f'{"" if status == 0 else " (failed)"}</li>' for target, status in results)
    stamp = datetime.now().strftime('%Y-%m-%d %H:%M')
    (REPORTS / 'index.html').write_text(
        '<!doctype html>\n<meta charset="utf-8">\n<title>reccmp reports</title>\n'
        f'<h1>reccmp reports</h1>\n<p>Generated {stamp}.</p>\n<ul>\n{rows}\n</ul>\n',
        encoding='utf-8')


def main() -> int:
    if len(sys.argv) < 2 or sys.argv[1] not in TOOLS:
        print(__doc__)
        return 2
    tool = sys.argv[1]
    args = sys.argv[2:]
    apply_fixes()
    if tool != 'reccmp':
        return run_tool(tool, args)
    if '--all' not in args:
        return run_tool(tool, with_report(args))
    args.remove('--all')
    results = []
    for target in build_targets():
        print(f'== {target}', flush=True)
        results.append((target, run_tool(tool, with_report(['--target', target] + args))))
    write_index(results)
    print(f'Reports: {(REPORTS / "index.html").resolve()}')
    return max(status for _, status in results) if results else 1


if __name__ == '__main__':
    sys.exit(main())
