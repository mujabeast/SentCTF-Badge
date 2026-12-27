"""Create a local preview from the bundled simulator on first launch."""
import shutil
from build import HERE, OUT, bundle

if __name__ == '__main__':
    OUT.mkdir(exist_ok=True)
    if not (OUT / 'badge.wasm').exists():
        shutil.copyfile(HERE / 'badge.wasm', OUT / 'badge.wasm')
    bundle()
