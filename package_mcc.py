"""Assemble the current runtime builds in MCC's installation layout."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import sys

root = Path(__file__).resolve().parent
win = 'MCC/Binaries/Win64/'
files = {
    'INSTALL.txt': 'INSTALL.txt',
    'H2AStutterFix-README.txt': 'stutter/README.txt',
    'halo2/mss64.dll': 'spatial-v3/mss64.dll',
    'halo2/mss64_tweaks.ini': 'spatial-v3/mss64_tweaks.ini',
    win + 'version.dll': 'stutter/version.dll',
    win + 'H2AStutterFix.ini': 'stutter/H2AStutterFix.ini',
    win + 'H4AudioProbe.addon64': 'halo4-atmos/H4AudioProbe.addon64',
}
output = Path(sys.argv[1])
with ZipFile(output, 'x', ZIP_DEFLATED) as archive:
    for name, source in files.items():
        archive.write(root / source, name)
with ZipFile(output) as archive:
    assert archive.testzip() is None
    assert set(archive.namelist()) == set(files)
    for name, source in files.items():
        assert archive.read(name) == (root / source).read_bytes()
print(f'Verified {len(files)} files in {output}')
