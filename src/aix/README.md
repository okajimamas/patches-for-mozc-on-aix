# Building Mozc on AIX

This is about the source tree that `scripts/prepare-source.sh` creates on Linux (`mozc-aix-src`).
It has the generated files and the dictionary, so Bazel is not needed on AIX.

## Requirements

Built with AIX 7.3 TL4 on POWER11 (it also runs on POWER10), and:

- Clang and libc++ 22 (LLVM), CMake, Ninja
- GTK 3.24, such as the one from [patches-for-gtk3-on-aix](https://github.com/okajimamas/patches-for-gtk3-on-aix).
  Its shared library members must have the same names as those in the GTK of your applications

## Build

```sh
export PATH=/opt/freeware/bin:$PATH OBJECT_MODE=64
GTK=/path/to/gtk3                     # GTK 3.24
CXXLIB=/path/to/libcxx                # headers of libc++
STATIC=/path/to/libcxx-static/lib     # static libc++, libc++abi and libunwind
export PKG_CONFIG_PATH=$GTK/lib/pkgconfig:$GTK/share/pkgconfig
CXXLIBS="-nostdlib++ $STATIC/libc++-static.a $STATIC/libc++abi-static.a $STATIC/libunwind-static.a -lpthreads"
cmake -S . -B build -G Ninja \
  -DMOZC_PREFIX=/opt/mozc -DMOZC_BUILD_GTK3=ON \
  -DCMAKE_C_COMPILER=/opt/llvm-22/bin/clang -DCMAKE_C_FLAGS=-m64 \
  -DCMAKE_CXX_COMPILER=/opt/llvm-22/bin/clang++ \
  -DCMAKE_CXX_FLAGS="-m64 -D__LIBC_NO_CPP_MATH_OVERLOADS__ -nostdinc++ -isystem $CXXLIB/include/c++/v1" \
  -DCMAKE_AR=/opt/llvm-22/bin/llvm-ar -DCMAKE_RANLIB=/opt/llvm-22/bin/llvm-ranlib \
  -DCMAKE_EXE_LINKER_FLAGS="-Wl,-bbigtoc -Wl,-blibpath:/usr/lib:/lib $CXXLIBS" \
  -DCMAKE_MODULE_LINKER_FLAGS="-Wl,-bbigtoc -L$GTK/lib -Wl,-blibpath:$GTK/lib:/opt/freeware/lib64:/opt/freeware/lib:/usr/lib:/lib $CXXLIBS"
ninja -C build
ninja -C build install    # writes to MOZC_PREFIX
```

Change the directories that begin with `/path/to/`. libc++ is linked statically, so that it is not
mixed with the one in AIX or in the applications, and is not needed at run time.

Without `-DMOZC_BUILD_GTK3=ON`, only the server, the helper for Emacs and the test are built.
`MOZC_PREFIX` is compiled in: the clients accept only the server in that directory.

## Test

```sh
/opt/mozc/mozc_aix_smoke_test | diff - mozc/aix/smoke_test_expected.txt
```

This prints nothing if the conversion works. The expected output is the same on all hosts.

## Use

Use an ordinary user. `mozc_server` does not work for root.

```sh
export GTK_IM_MODULE=mozc
export GTK_IM_MODULE_FILE=/opt/mozc/gtk-3.0/immodules.cache
```

Ctrl+Space or the Zenkaku/Hankaku key turns Japanese input on and off. `mozc_server` starts by
itself.

| Window | Command | Key while Japanese input is on |
|---|---|---|
| Settings | `/opt/mozc/mozc_tool` | Ctrl+F12 |
| Add a word | `/opt/mozc/mozc_tool --mode=word_register_dialog` | Ctrl+F7 |
| User dictionary | `/opt/mozc/mozc_tool --mode=dictionary_tool` | |

These windows are written with GTK 3 and take the place of the Qt version of `mozc_tool`. Their
text is in Japanese only.

## RPM package

`rpm/mozc-unofficial.spec` makes a package that uses a shared GTK 3 in `/opt/gtk3-common`, from
another unofficial package, `gtk3-common-unofficial`
(sources: [patches-for-gtk3-on-aix](https://github.com/okajimamas/patches-for-gtk3-on-aix)). See the top of the file for the options, and
[`rpm/README.AIX`](rpm/README.AIX) for the installed package. The source file of the package is
`mozc-aix-src.tar.gz`.
