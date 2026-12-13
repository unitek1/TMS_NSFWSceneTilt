"""Exercise production window code against a small deterministic scene graph."""
from pathlib import Path
import subprocess
import tempfile
root = Path(__file__).resolve().parents[1]
source = (root / 'src/NSTVRViewWindow.inl').read_text()
start = source.index('void Install() {')
end = source.index('} // namespace VRViewWindow', start)
# Hook installation is checked by the Windows build and exact runtime signatures.
source = source[:start] + source[end:]
harness = (root / 'tests/vr_view_window_harness.cpp.in').read_text()
with tempfile.TemporaryDirectory(prefix='nst-view-test-') as directory:
    cpp = Path(directory) / 'test.cpp'
    binary = Path(directory) / 'test'
    cpp.write_text(harness.replace('// @NST_VIEW_WINDOW_IMPLEMENTATION@', source))
    subprocess.run(['g++', '-std=c++20', '-O2', '-pthread', str(cpp), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
