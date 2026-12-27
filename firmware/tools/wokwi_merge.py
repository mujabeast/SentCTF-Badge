"""Build a full simulator image; never use a padded image to update a provisioned badge."""
from pathlib import Path
Import('env')


def merge_images(source, target, env):
    extras = env.get('FLASH_EXTRA_IMAGES', [])
    parts = [(int(offset, 0) if isinstance(offset, str) else offset,
              Path(env.subst(str(path)))) for offset, path in extras]
    parts.append((int(env.subst('$ESP32_APP_OFFSET'), 0), Path(str(target[0]))))
    parts.sort()
    if [offset for offset, _ in parts] != [0, 0x8000, 0xe000, 0x10000]:
        raise ValueError('Unexpected S3 layout. Verify offsets before simulating.')
    image = bytearray()
    for offset, path in parts:
        if offset < len(image):
            raise ValueError('Overlapping simulation images')
        image.extend(b'\xff' * (offset - len(image)))
        image.extend(path.read_bytes())
    out = Path(env.subst('$BUILD_DIR')) / 'firmware.merged.bin'
    out.write_bytes(image)
    print('Full Wokwi image generated: ' + str(out))


env.AddPostAction('$BUILD_DIR/${PROGNAME}.bin', merge_images)
