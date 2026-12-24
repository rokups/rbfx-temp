#!/usr/bin/env python3
# Copyright (c) 2026 the rbfx project.
# This work is licensed under the terms of the MIT license.
# For a copy, see <https:#opensource.org/licenses/MIT> or the accompanying LICENSE file.

"""Check that PackageTool and PackageTool.py write the same packages. Usage: PackageToolTest.py <PackageTool executable>"""

import os
import struct
import subprocess
import sys
import tempfile

from PackageTool import PackageFile

TOOLS = {
    'cpp': [sys.argv[1]],
    'py': [sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'PackageTool.py')],
}


def run(tool: str, *args: str) -> str:
    return subprocess.run(TOOLS[tool] + list(args), check=True, stdout=subprocess.PIPE).stdout.decode('utf-8')


def read(path: str) -> bytes:
    with open(path, 'rb') as f:
        return f.read()


def unpack(path: str) -> dict:
    """Return the data of each file in the package."""
    pkg = PackageFile(path)
    package = read(path)
    result = {}
    for name, (offset, size, _) in pkg.entries.items():
        if pkg.compressed:
            import lz4.block
            data = b''
            while len(data) < size:
                unpacked, packed = struct.unpack_from('<HH', package, offset)
                offset += 4
                data += lz4.block.decompress(package[offset:offset + packed], uncompressed_size=unpacked)
                offset += packed
        else:
            data = package[offset:offset + size]
        result[name] = data
    return result


def main():
    try:
        import lz4.block  # noqa: F401
        modes = [[], ['prefix'], ['-c']]
    except ImportError:
        print("The lz4 module is not installed, compressed packages are not compared")
        modes = [[], ['prefix']]

    with tempfile.TemporaryDirectory() as root:
        data = os.path.join(root, 'data')
        packed = {
            'a.bin': bytes(range(256)) * 300,
            'b/empty.txt': b'',
            'b/text.txt': b'some text\n' * 10000,
        }
        files = {**packed, 'b/skip.bak': b'x', 'skip.rule': b'x'}
        if os.name != 'nt':  # Windows has an attribute for hidden files
            files.update({'.hidden': b'x', 'b/.hidden': b'x', '.dir/file.txt': b'x'})
        for name, content in files.items():
            path = os.path.join(data, name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'wb') as f:
                f.write(content)
        if os.name != 'nt':
            os.symlink(os.path.join(data, 'b'), os.path.join(data, 'link'))
            packed.update({'link/empty.txt': packed['b/empty.txt'], 'link/text.txt': packed['b/text.txt']})

        for mode in modes:
            paks = {tool: os.path.join(root, tool + '.pak') for tool in TOOLS}
            for tool, pak in paks.items():
                run(tool, data, pak, '-q', *mode)

            prefix = 'prefix/' if 'prefix' in mode else ''
            for pak in paks.values():
                assert unpack(pak) == {prefix + name: content for name, content in packed.items()}, (mode, pak)
                for option in ['-i', '-l'] + (['-L'] if '-c' in mode else []):
                    # The tools round the ratio in a different way
                    lists = [[line.split('\tratio')[0] for line in run(tool, option, pak).splitlines()] for tool in TOOLS]
                    assert lists[0] == lists[1], (mode, option, lists)

            # The compressed bytes can differ between versions of LZ4
            if '-c' not in mode:
                assert read(paks['cpp']) == read(paks['py']), mode

        # An error keeps the old package and leaves no temporary file
        old = {tool: read(pak) for tool, pak in paks.items()}
        if hasattr(os, 'geteuid') and os.geteuid() != 0:
            os.chmod(os.path.join(data, 'b/text.txt'), 0)
            for tool, pak in paks.items():
                assert subprocess.run(TOOLS[tool] + [data, pak, '-q'], stderr=subprocess.DEVNULL).returncode != 0
                assert read(pak) == old[tool]
                assert not os.path.exists(pak + '.tmp')


if __name__ == '__main__':
    main()
