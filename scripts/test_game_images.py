"""Check the game-image registry and its generated consumers stay consistent."""
import re

import generate_game_images as registry


def main():
    records = registry.load_records()
    hashes = [record['sha256'] for record in records]
    if len(hashes) != len(set(hashes)):
        raise AssertionError('Duplicate accepted image hash')
    outputs = registry.render(records)
    for kind, path in registry.OUTPUTS.items():
        if not path.is_file():
            raise AssertionError(f'Missing generated file: {path}')
        if path.read_text(encoding='utf-8') != outputs[kind]:
            raise AssertionError(f'Stale generated file: {path}')
    # A partial C initializer is valid C and silently zero-fills, so compare the
    # complete byte sequence, not just the first line.
    header = registry.OUTPUTS['header'].read_text(encoding='utf-8')
    body = header[header.index('CoopGameImageHashes'):header.index('#endif')]
    compiled = ''.join(re.findall(r'0x([0-9a-f]{2})', body))
    expected = ''.join(record['sha256'] for record in records)
    if compiled != expected:
        raise AssertionError('Generated C hash table is truncated or reordered')
    print(f'PASS: {len(records)} accepted image hash(es), complete C table and all generated consumers are current')


if __name__ == '__main__':
    main()
