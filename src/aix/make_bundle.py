#!/usr/bin/env python3
# Copyright 2026 okajimamas
# SPDX-License-Identifier: BSD-3-Clause

"""Creates a self-contained source tree that builds Mozc without Bazel.

Bazel does not run on AIX, and the dictionary generators require a little endian
host. So the generated sources and the dictionary are created with Bazel on
Linux, and this script gathers them, together with the exact set of sources that
Bazel compiles, into a directory that only needs CMake and a C++20 compiler.

Run it with scripts/prepare-source.sh of the repository of this port, or do the
same in the src directory of the patched Mozc:
  T="//server:mozc_server //unix/emacs:mozc_emacs_helper"
  F="--config=oss_linux --config=release_build"
  bazel build $F $T //data_manager/oss:mozc_dataset_for_oss \
      //dictionary:pos_map
  bazel aquery $F "mnemonic('CppCompile', deps(set($T)))" \
      --output=jsonproto > /tmp/aquery.json
  python3 aix/make_bundle.py --aquery=/tmp/aquery.json --output=/tmp/mozc-aix
"""

import argparse
import filecmp
import html
import json
import os
import pathlib
import re
import shutil
import subprocess
import tempfile

# Not needed at runtime. gzip_stream is the only user of zlib.
EXCLUDED = ('external/zlib+/', 'protobuf/io/gzip_stream.cc')
# Sources that belong to a particular program and not to the common library.
MAINS = (
    'server/mozc_server_main.cc',
    'unix/emacs/mozc_emacs_helper.cc',
)
# Extra files that are not a part of the Bazel targets above.
EXTRA_DIRS = ('aix', 'aix/rpm', 'unix/gtk3')
EXTRA_FILES = (
    'client/user_dictionary/user_dictionary_importer.cc',
    'client/user_dictionary/user_dictionary_storage.cc',
    'converter/converter_main.cc',
    'converter/pos_id_printer.cc',
    'data/images/product_icon_32bpp-128.png',
    'data/images/unix/ime_product_icon_opensource-32.png',
    'request/request_test_util.h',
    'unix/emacs/mozc.el',
)
# Data and libraries in credits_en.html that are parts of this port. The others
# have their own license files, or are for the other platforms.
CREDITS = (
    'IPAdic',
    'Okinawa dictionary',
    'Tamachi Phonetic Kanji Alphabet',
    'zipcode',
    'zipcode for jigyosyo',
)
HEADER_SUFFIXES = ('.h', '.inc', '.hpp', '.def')


def parse_sources(path):
  """Returns the target-configuration sources in the aquery result."""
  with open(path, encoding='utf-8') as f:
    actions = json.load(f)['actions']
  sources = set()
  for action in actions:
    args = action['arguments']
    if '-c' not in args or '-o' not in args:
      continue
    if '-exec' in args[args.index('-o') + 1].split('/')[1]:
      continue
    source = args[args.index('-c') + 1]
    if not any(e in source for e in EXCLUDED):
      sources.add(source)
  return sorted(sources)


def destination(source):
  """Maps a path in the Bazel execroot to the path in the bundle."""
  parts = pathlib.PurePosixPath(source).parts
  if parts[0] == 'bazel-out':
    rest = '/'.join(parts[3:])
    if '/_virtual_imports/' in rest:
      return 'third_party/protobuf_gen/' + rest.split('_virtual_imports/')[
          1].split('/', 1)[1]
    return 'gen/' + rest
  if parts[0] == 'external':
    return f"third_party/{parts[1].rstrip('+')}/" + '/'.join(parts[2:])
  return 'mozc/' + source


def copy(src, dest):
  """Copies a file, keeping the timestamp of an identical file for rebuilds."""
  if dest.exists() and filecmp.cmp(src, dest, shallow=False):
    return
  dest.parent.mkdir(parents=True, exist_ok=True)
  shutil.copyfile(src, dest)


def copy_headers(src_dir, dest_dir, skip=()):
  for root, dirs, files in os.walk(src_dir):
    dirs[:] = [
        d for d in dirs
        if d not in skip and not d.startswith(('bazel-', '_'))
        and not d.endswith('.runfiles')
    ]
    for name in files:
      if name.endswith(HEADER_SUFFIXES):
        path = pathlib.Path(root) / name
        copy(path, dest_dir / path.relative_to(src_dir))


def dictionary_licenses(path):
  """Returns the licenses of the dictionary data in credits_en.html."""
  text = re.sub(
      r'<(style|script)\b.*?</\1>', '', path.read_text(encoding='utf-8'),
      flags=re.DOTALL)
  text = html.unescape(re.sub(r'<[^>]+>', '', text))
  result = []
  for name in CREDITS:
    title = f'{name} is licensed as follows:'
    # Each license is followed by the name and the homepage of the next one.
    body = re.split(rf'^\s*{re.escape(title)}', text, flags=re.MULTILINE)[1]
    body = re.split(r'\n[^\n]+\n\s*homepage\b|\Z', body)[0]
    result.append(f'{title}\n\n{body.strip()}\n')
  return ('\n' + '-' * 78 + '\n\n').join(result)


def main():
  parser = argparse.ArgumentParser()
  parser.add_argument('--aquery', required=True)
  parser.add_argument('--output', required=True)
  args = parser.parse_args()

  final_out = pathlib.Path(args.output)
  # Patched files must not get new timestamps when their contents are the same.
  temporary = tempfile.TemporaryDirectory(dir=final_out.resolve().parent)
  out = pathlib.Path(temporary.name)
  src = pathlib.Path.cwd()
  execroot = (src / 'bazel-src').resolve()
  # The links in execroot/external depend on the last build.
  output_base = execroot.parent.parent
  bin_dir = (src / 'bazel-bin').resolve()

  lists = {'mozc': [], 'abseil': [], 'protobuf': []}
  for source in parse_sources(args.aquery):
    dest = destination(source)
    if dest.startswith('mozc/'):
      base = src
    elif source.startswith('external/'):
      base = output_base
    else:
      base = execroot
    copy(base / source, out / dest)
    if source in MAINS:
      continue
    if 'abseil-cpp' in dest:
      lists['abseil'].append(dest)
    elif 'third_party/protobuf' in dest:
      lists['protobuf'].append(dest)
    else:
      lists['mozc'].append(dest)

  copy_headers(src, out / 'mozc', skip=('win32', 'mac', 'ios', 'android'))
  # Uses mozc.data instead of the embedded data in oss.
  copy_headers(bin_dir, out / 'gen', skip=('external', 'oss', 'testing'))
  ext = output_base / 'external'
  copy_headers(ext / 'abseil-cpp+/absl', out / 'third_party/abseil-cpp/absl')
  copy_headers(ext / 'protobuf+/src', out / 'third_party/protobuf/src')
  copy_headers(
      ext / 'protobuf+/third_party/utf8_range',
      out / 'third_party/protobuf/third_party/utf8_range',
  )
  gen = bin_dir / 'external/protobuf+/src/google/protobuf/_virtual_imports'
  for path in gen.glob('*/google/protobuf/*.h'):
    copy(path, out / 'third_party/protobuf_gen/google/protobuf' / path.name)

  for directory in EXTRA_DIRS:
    if (src / directory).is_dir():
      for path in (src / directory).iterdir():
        if path.is_file():
          copy(path, out / 'mozc' / directory / path.name)
  for name in EXTRA_FILES:
    copy(src / name, out / 'mozc' / name)
  for license_file, name in (
      (src.parent / 'LICENSE', 'mozc'),
      (src / 'aix/licenses/mozc-aix.txt', 'mozc-aix'),
      (ext / 'abseil-cpp+/LICENSE', 'abseil-cpp'),
      (ext / 'protobuf+/LICENSE', 'protobuf'),
      (ext / 'protobuf+/third_party/utf8_range/LICENSE', 'utf8_range'),
      (
          ext / '+http_archive+ja_usage_dict/LICENSE',
          'japanese-usage-dictionary',
      ),
      (src / 'aix/licenses/unicode.txt', 'unicode'),
      (src / 'aix/licenses/libcxx.txt', 'libcxx'),
  ):
    copy(license_file, out / 'licenses' / f'{name}.txt')
  (out / 'licenses/dictionary.txt').write_text(
      dictionary_licenses(src / 'data/installer/credits_en.html'),
      encoding='utf-8')
  copy(bin_dir / 'data_manager/oss/mozc.data', out / 'data/mozc.data')
  copy(src / 'aix/CMakeLists.txt', out / 'CMakeLists.txt')
  with open(src / 'aix/third_party.patch', encoding='utf-8') as f:
    subprocess.run(['patch', '-p1', '-d', out], stdin=f, check=True)
  with open(out / 'sources.cmake', 'w', encoding='utf-8') as f:
    for name, files in lists.items():
      f.write(f'set({name.upper()}_SOURCES\n')
      f.writelines(f'  {path}\n' for path in files)
      f.write(')\n')

  for path in out.rglob('*'):
    if path.is_file():
      copy(path, final_out / path.relative_to(out))
  temporary.cleanup()


if __name__ == '__main__':
  main()
