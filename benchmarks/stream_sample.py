"""生成大包解压实测用的 2.25 GiB 样本和 SHA-256 清单。"""
import argparse
import hashlib
import json
import os
import random
from pathlib import Path


MIB = 1 << 20
TIMESTAMP = 1700000000


def generate(output):
    output.mkdir(parents=True, exist_ok=False)
    sample = output / 'sample'
    sample.mkdir()
    files = {}
    for i in range(144):
        rng = random.Random(320000 + i)
        path = sample / f'{i:03d}.bin'
        digest = hashlib.sha256()
        with path.open('xb') as stream:
            for j in range(8):
                # 每块 2 MiB，随机字节和重复数据各占四分之一，其余为模拟日志。
                header = (f'2026-12-01T{i % 24:02d}:{j:02d}:03Z '
                          f'sensor={i:04d} region={i % 9:02d} ').encode('ascii')
                rows = b''.join(
                    header + b'id=%06d metric=%05d status=%03d\n' %
                    (k, (17 * k + i + j) % 10007, 200 + k % 6)
                    for k in range(13900)
                )
                block = rng.randbytes(MIB // 2) + rng.randbytes(16384) * 32 + rows[:MIB]
                stream.write(block)
                digest.update(block)
        os.utime(path, (TIMESTAMP, TIMESTAMP))
        files[f'sample/{path.name}'] = [path.stat().st_size, digest.hexdigest()]

    # 最后固定目录时间，避免创建文件改变压缩包中的时间戳。
    os.utime(sample, (TIMESTAMP, TIMESTAMP))
    manifest = (json.dumps(files, sort_keys=True, indent=2) + '\n').encode('utf-8')
    (output / 'manifest.json').write_bytes(manifest)
    print('manifest.json SHA-256:', hashlib.sha256(manifest).hexdigest())


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path, help='新建的输出目录，不能已存在')
    args = parser.parse_args()
    try:
        generate(args.output)
    except FileExistsError:
        parser.error('路径已存在，请指定新的输出目录。')
