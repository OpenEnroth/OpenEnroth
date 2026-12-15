#!/usr/bin/env python3
"""
Collects font files out of a pile of archives into a content-addressed store, for `FontTool search`.

Every font is written once to `STORE/<sha256[:2]>/<sha256>.<ext>`, however many archives carry it, and
`STORE/index.tsv` maps each hash back to every place it was found. Zips are read with zipfile where it can, and other
archives are unpacked into a scratch directory, rar with `unar` and the rest with `7z`. Nested archives are copied to
a scratch file first. Nothing in the archives is ever executed, and fonts are stored under their hash, never under a
member name.

Usage: collect_fonts.py STORE ARCHIVE_OR_DIR... [--jobs N]
"""

import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from concurrent.futures import ProcessPoolExecutor, as_completed

FONT_EXTENSIONS = {'ttf', 'otf', 'ttc', 'otc', 'tt', 'pfb', 'pfa', 'dfont', 'woff'}
ARCHIVE_EXTENSIONS = {'zip', 'rar', '7z'}
MAX_DEPTH = 4  # Nesting limit, so that a zip bomb of zips can't recurse forever.
MAX_FONT_SIZE = 64 << 20  # Bigger "fonts" are CJK monsters or garbage, neither is a bitmap game font's source.
ZIPFILE_METHODS = {zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED, zipfile.ZIP_BZIP2, zipfile.ZIP_LZMA}


def is_later_volume(name):
    """Unpacking a multi-volume rar from its first volume reads all the others, so only the first one is opened."""
    match = re.search(r'\.part(\d+)\.rar$', name, re.IGNORECASE)
    return match is not None and int(match.group(1)) > 1


def extension(name):
    _, dot, ext = name.rpartition('.')
    return ext.lower() if dot else ''


def open_zip(path):
    """Opens a zip with zipfile, or returns None for a zip that only 7z can read."""
    try:
        archive = zipfile.ZipFile(path)
    except Exception:
        return None  # zipfile chokes on some zip64 directories and on names that aren't valid UTF-8.
    if any(info.compress_type not in ZIPFILE_METHODS for info in archive.infolist()):
        archive.close()
        return None  # Deflate64, Implode and the other methods zipfile can't decompress.
    return archive


class Collector:
    def __init__(self, store):
        self.store = store
        self.lines = []
        self.errors = []

    def add_font(self, data, ext, origin):
        sha = hashlib.sha256(data).hexdigest()
        directory = os.path.join(self.store, sha[:2])
        path = os.path.join(directory, f'{sha}.{ext}')
        if not os.path.exists(path):
            os.makedirs(directory, exist_ok=True)
            temp = f'{path}.{os.getpid()}.tmp'
            with open(temp, 'wb') as f:
                f.write(data)
            os.replace(temp, path)  # Atomic, two workers finding the same font both end up with one good file.
        self.lines.append(f'{sha}\t{ext}\t{len(data)}\t{origin}\n')

    def add_archive(self, path, origin, depth):
        try:
            archive = open_zip(path) if extension(path) == 'zip' else None
            if archive:
                with archive:
                    self.add_zip(archive, origin, depth, 0, 1)
            else:
                self.add_unpacked(path, origin, depth)
        except Exception as e:
            self.errors.append(f'{origin}: {e}\n')

    def add_zip(self, archive, origin, depth, shard, shards):
        for i, info in enumerate(archive.infolist()):
            if i % shards != shard or info.is_dir():
                continue
            ext = extension(info.filename)
            member = f'{origin}!{info.filename}'
            try:
                if ext in FONT_EXTENSIONS and 0 < info.file_size <= MAX_FONT_SIZE:
                    self.add_font(archive.read(info), ext, member)
                elif ext in ARCHIVE_EXTENSIONS and depth < MAX_DEPTH and not is_later_volume(info.filename):
                    with tempfile.TemporaryDirectory(dir=self.store, prefix='.scratch-') as scratch:
                        source = os.path.join(scratch, f'archive.{ext}')
                        with archive.open(info) as src, open(source, 'wb') as dst:
                            shutil.copyfileobj(src, dst)
                        self.add_archive(source, member, depth + 1)
            except Exception as e:
                self.errors.append(f'{member}: {e}\n')

    def add_unpacked(self, source, origin, depth):
        with tempfile.TemporaryDirectory(dir=self.store, prefix='.scratch-') as scratch:
            target = os.path.join(scratch, 'out')
            os.mkdir(target)
            # Distribution builds of 7z leave out the non-free rar codec, and extract every rar member as an empty file.
            if extension(source) == 'rar':
                command = ['unar', '-q', '-f', '-D', '-p', '', '-o', target, source]
            else:
                command = ['7z', 'x', '-y', '-bd', '-p', f'-o{target}', source]
            result = subprocess.run(command, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                                    stderr=subprocess.DEVNULL, timeout=4 * 3600)
            if result.returncode != 0:
                self.errors.append(f'{origin}: {command[0]} exited with {result.returncode}, '
                                   'extraction may be partial\n')
            for root, _, files in os.walk(target):
                for name in files:
                    path = os.path.join(root, name)
                    if os.path.islink(path) or not os.path.isfile(path):
                        continue
                    ext = extension(name)
                    member = f'{origin}!{os.path.relpath(path, target)}'
                    if ext in FONT_EXTENSIONS and 0 < os.path.getsize(path) <= MAX_FONT_SIZE:
                        with open(path, 'rb') as f:
                            self.add_font(f.read(), ext, member)
                    elif ext in ARCHIVE_EXTENSIONS and depth < MAX_DEPTH and not is_later_volume(name):
                        self.add_archive(path, member, depth + 1)


def run_task(task):
    store, path, shard, shards = task
    collector = Collector(store)
    ext = extension(path)
    try:
        if ext == 'zip':
            archive = open_zip(path)
            if archive:
                with archive:
                    collector.add_zip(archive, path, 0, shard, shards)
            elif shard == 0:
                collector.add_unpacked(path, path, 0)
        elif ext in ARCHIVE_EXTENSIONS:
            collector.add_unpacked(path, path, 0)
        elif 0 < os.path.getsize(path) <= MAX_FONT_SIZE:
            with open(path, 'rb') as f:
                collector.add_font(f.read(), ext, path)
    except Exception as e:
        collector.errors.append(f'{path}: {e}\n')

    part = os.path.join(store, 'parts', f'{hashlib.sha1(os.fsencode(path)).hexdigest()}.{shard}')
    # Names that aren't valid UTF-8 come out of os.walk with lone surrogates, which only surrogateescape can write.
    with open(f'{part}.tsv', 'w', encoding='utf-8', errors='surrogateescape') as f:
        f.writelines(collector.lines)
    with open(f'{part}.err', 'w', encoding='utf-8', errors='surrogateescape') as f:
        f.writelines(collector.errors)
    return path, shard, len(collector.lines), len(collector.errors)


def main():
    parser = argparse.ArgumentParser(description='Collect fonts from archives into a deduplicated store.')
    parser.add_argument('store')
    parser.add_argument('inputs', nargs='+')
    parser.add_argument('--jobs', type=int, default=os.cpu_count())
    args = parser.parse_args()
    sys.stdout.reconfigure(errors='backslashreplace')

    for tool in ['7z', 'unar']:
        if not shutil.which(tool):
            sys.exit(f'{tool} is required to unpack archives')

    store = os.path.abspath(args.store)
    os.makedirs(os.path.join(store, 'parts'), exist_ok=True)

    files = []
    for source in args.inputs:
        if os.path.isdir(source):
            for root, dirs, names in os.walk(source):
                dirs[:] = [d for d in dirs if os.path.abspath(os.path.join(root, d)) != store]
                files += [os.path.join(root, name) for name in names]
        else:
            files.append(source)
    files = [os.path.abspath(f) for f in files
             if extension(f) in FONT_EXTENSIONS | ARCHIVE_EXTENSIONS and os.path.isfile(f) and not is_later_volume(f)]

    # Big zips are split into shards by member index, so that one huge zip doesn't run on a single core.
    shard_size = 1 << 30
    tasks = []
    for path in sorted(files, key=os.path.getsize, reverse=True):
        shards = max(1, os.path.getsize(path) // shard_size) if extension(path) == 'zip' else 1
        tasks += [(store, path, shard, shards) for shard in range(shards)]

    # A worker killed for running out of memory makes the executor raise BrokenProcessPool, a Pool would hang instead.
    with ProcessPoolExecutor(args.jobs) as executor:
        futures = [executor.submit(run_task, task) for task in tasks]
        for done, future in enumerate(as_completed(futures), 1):
            path, shard, count, errors = future.result()
            print(f'[{done}/{len(tasks)}] {path} #{shard}: {count} fonts, {errors} errors', flush=True)

    with open(os.path.join(store, 'index.tsv'), 'wb') as index:
        for name in sorted(os.listdir(os.path.join(store, 'parts'))):
            if name.endswith('.tsv'):
                with open(os.path.join(store, 'parts', name), 'rb') as part:
                    shutil.copyfileobj(part, index)


if __name__ == '__main__':
    main()
