# Mozc for AIX (unofficial)

This is a port of [Mozc](https://github.com/google/mozc), a Japanese input method, to IBM AIX on
POWER (64-bit, big endian). With it you can type Japanese in GTK 3 applications on AIX.

This is part of a personal project to port modern software to AIX, using AI. The full list is at
[porting-to-aix-with-ai](https://github.com/okajimamas/porting-to-aix-with-ai).

**This is an unofficial port.** It is not made, reviewed or supported by Google, the Mozc authors or
IBM, and it comes with no warranty.

## Why this exists

I like AIX, and it made me sad that there is not a single supported web browser for it. So I decided to
see modern software running on AIX, using AI.

This is an experimental project, not a polished or production-ready port, and it has only been tested
lightly. If you use AIX, I hope it saves you some time.

## Credits

What makes Japanese input work here is Mozc, not this port. This repository has only what was needed
to run it on AIX. Many thanks to the people who made the originals and share them freely:

- **[Mozc](https://github.com/google/mozc)**: Google Inc. and the contributors, including those named
  in its [`AUTHORS`](https://github.com/google/mozc/blob/master/AUTHORS) and
  [`CONTRIBUTORS`](https://github.com/google/mozc/blob/master/CONTRIBUTORS) and
  [everyone in its history](https://github.com/google/mozc/graphs/contributors). Mozc originates from
  Google Japanese Input.
- **IPAdic**, the base of the dictionary: Nara Institute of Science and Technology. A large part of its
  entries originates from ICOT Free Software.
- **Okinawa dictionary**: its authors, and the people who contributed dictionaries to it.
- **[Japanese Usage Dictionary](https://github.com/hiroyuki-komatsu/japanese-usage-dictionary)**:
  Hiroyuki Komatsu, Shoji Ogura and Tsuyoshi Horo.
- **Tamachi Phonetic Kanji Alphabet**: its development team.
- **Postal code data**: Japan Post.
- **[Abseil](https://github.com/abseil/abseil-cpp)**,
  **[Protocol Buffers](https://github.com/protocolbuffers/protobuf)**,
  **[GTK](https://www.gtk.org/)** and **[LLVM](https://llvm.org/)**: their authors.

Problems on AIX are most likely caused by this port, not by the originals. Please report them
[here](../../issues), and not to the Mozc project or the others above.

## How this was made

**The code in this repository was written by Claude Code**, the AI coding tool of Anthropic, directed
by okajimamas. Claude Code also wrote the documents and ran the tests listed under
[What was tested](#what-was-tested).
okajimamas has used the port in Firefox on AIX.

These parts were written by others, and not by Claude Code:

- the lines of Mozc, Abseil and Protocol Buffers that the patches quote
- the table for kana input in `src/unix/gtk3/key_translator.cc`. It is copied from
  `unix/ibus/key_translator.cc` of Mozc, which the rest of the file is also based on
- the words in `src/aix/smoke_test_expected.txt`, the output of the conversion test. They come from the
  dictionary and the other data of Mozc
- the license texts of the originals

## What is here

This repository has only source code: the changes and the new files. It has no built programs or
packages, so you build them yourself. Mozc itself is not copied here. It is
downloaded from its own repository, at the commit the port is based on:
[`3ad5dc3`](https://github.com/google/mozc/commit/3ad5dc3e78f4104d9ce24ab573eb0767ce87052d)
(version 3.35.6354).

| Path | Contents |
|---|---|
| `patches/0001-big-endian.patch` | Changes to Mozc: reads the little endian data set on big endian hosts |
| `patches/0002-aix.patch` | Changes to Mozc: AIX support, mostly in the communication with the server |
| `src/unix/gtk3/` | New: input method module for GTK 3, and windows for the settings and the user dictionary |
| `src/aix/` | New: CMake build for AIX, a conversion test, small patches for Abseil and Protocol Buffers |
| `src/aix/rpm/` | New: spec file to build an RPM package yourself |
| `scripts/prepare-source.sh` | Creates the source tree for the build on AIX |
| `LICENSE`, `NOTICE.md`, `licenses/` | Licenses |

## How to build

Bazel does not run on AIX, so the build has two steps.

1. On x86-64 Linux, create a source tree with the generated files and the dictionary. This needs
   Git, Python 3, a C++20 compiler and [Bazelisk](https://github.com/bazelbuild/bazelisk):

   ```sh
   scripts/prepare-source.sh /path/to/work
   ```

2. Copy `/path/to/work/mozc-aix-src.tar.gz` to AIX, and build it with CMake as described in
   [`src/aix/README.md`](src/aix/README.md). It also explains how to use the input method.

The same source tree builds on Linux with GCC or Clang, which is useful for development:

```sh
cmake -S mozc-aix-src -B build -G Ninja -DMOZC_PREFIX=/tmp/mozc -DMOZC_BUILD_GTK3=ON
ninja -C build install
/tmp/mozc/mozc_aix_smoke_test | diff - mozc-aix-src/mozc/aix/smoke_test_expected.txt
```

## What was tested

On AIX 7.3 TL4, Japanese input works in Firefox 153 on POWER11, and in a small GTK 3 program on POWER10
and POWER11. The settings, the user dictionary and the conversion test also work on both.

## Known limits

- 64-bit GTK 3 applications only. There is no support for GTK 4, Qt or XIM.
- The module and the application must use the same GTK libraries, with the same member names in the
  archives.
- `mozc_server` does not work for root.
- The windows for the settings and the dictionary are in Japanese only.
- GTK 3 for AIX is not included. See [patches-for-gtk3-on-aix](https://github.com/okajimamas/patches-for-gtk3-on-aix). The spec
  file needs the `gtk3-common-unofficial` package from there.

## License

The new files are under the [3-Clause BSD License](LICENSE), like Mozc. Mozc, its dictionary data and
the libraries have their own licenses. See [`NOTICE.md`](NOTICE.md).

Google, IBM, AIX and POWER are names or trademarks of their owners, and are used here only to say
what this port is for.
