# Copyright 2026 okajimamas
# SPDX-License-Identifier: BSD-3-Clause

# Unofficial AIX package of Mozc.
# Build:  rpmbuild --define "_topdir <dir>" --define "llvm <dir>" --define "libcxx <dir>" \
#           --define "gtkroot <dir>" -bb mozc-unofficial.spec
#         rpmbuild --define "_topdir ." -bs mozc-unofficial.spec
%global app      mozc
%global appdir   /opt/%{app}
%global commit   3ad5dc3e78f4104d9ce24ab573eb0767ce87052d
%global gtkdir   /opt/gtk3-common
%global immodule %{gtkdir}/lib/gtk-3.0/3.0.0/immodules/im-mozc.so
%{!?llvm:    %global llvm    /opt/llvm-22}
# LLVM C++ runtime with static libraries that do not contain paths of the build machine.
%{!?libcxx:  %global libcxx  /opt/libcxx-22}
# The directory in which gtk3-common-unofficial and its -devel are unpacked. Empty if installed.
# Sources: https://github.com/okajimamas/patches-for-gtk3-on-aix
%{!?gtkroot: %global gtkroot %{nil}}
%{!?jobs:    %global jobs    2}

# Nothing that identifies the build machine or a person goes into the package.
%global _buildhost            aix-build.invalid
%global packager              Unofficial build
%global vendor                Unofficial build (not affiliated with the upstream project)
%global debug_package         %{nil}

Name:           mozc-unofficial
Version:        3.35.6354
Release:        3
Summary:        Japanese input method for GTK 3 applications (unofficial AIX port of Mozc)
# LicenseRef-Public-Domain is the Okinawa dictionary. LicenseRef-Japan-Post is the postal code data, on
# which Japan Post claims no copyright. Both texts are in licenses/dictionary.txt of the source.
License:        BSD-3-Clause AND BSD-2-Clause AND MIT AND Apache-2.0 AND (Apache-2.0 WITH LLVM-exception) AND NAIST-2003 AND Unicode-3.0 AND LicenseRef-Public-Domain AND LicenseRef-Japan-Post
URL:            https://github.com/google/mozc
Group:          User Interface/X
Vendor:         %{vendor}
Packager:       %{packager}
# Upstream %%{commit} with the AIX port, Abseil, Protocol Buffers and the generated files,
# gathered on Linux by mozc/aix/make_bundle.py in the archive.
Source0:        mozc-aix-src.tar.gz
Source1:        README.AIX
BuildRoot:      %{_topdir}/BUILDROOT/%{name}-%{version}-%{release}

# The automatic dependencies would name the libraries in gtk3-common, which it does not provide.
AutoReqProv:    no
Requires:       gtk3-common(abi) = 1
Requires:       glib2 >= 2.87.3
Requires:       /bin/sh

%description
Mozc is a Japanese input method. This package has the conversion server, an
input method module for GTK 3 applications, and windows for the settings and
the user dictionary. It is an unofficial AIX port of Mozc, which is modified
and is not made or supported by the Mozc authors.
Read %{appdir}/doc/README.AIX to enable it.

%prep
%setup -q -n mozc-aix-src

%build
export PATH=/opt/freeware/bin:/usr/bin:/usr/sbin:/sbin OBJECT_MODE=64
SRC=$(pwd)
GTK=%{gtkroot}%{gtkdir}
# The .pc files of an unpacked copy name the final directory.
rm -rf pc work
mkdir pc
for f in $GTK/lib/pkgconfig/*.pc $GTK/share/pkgconfig/*.pc; do
  [ -f "$f" ] || continue
  sed "s,%{gtkdir},$GTK,g" "$f" > pc/$(basename "$f")
done
export PKG_CONFIG_PATH=$SRC/pc:/opt/freeware/lib64/pkgconfig:/opt/freeware/lib/pkgconfig:/opt/freeware/share/pkgconfig
MAP="-ffile-prefix-map=$SRC=mozc -ffile-prefix-map=%{libcxx}=libcxx -ffile-prefix-map=%{llvm}=llvm -ffile-prefix-map=$GTK=%{gtkdir}"
L=%{libcxx}/lib
CXXLIBS="-nostdlib++ $L/libc++-static.a $L/libc++abi-static.a $L/libunwind-static.a -lpthreads"
cmake -S . -B work -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_SKIP_RPATH=ON \
  -DMOZC_PREFIX=%{appdir} -DMOZC_MIN_LOG_LEVEL=1 -DMOZC_BUILD_GTK3=ON \
  -DMOZC_GTK_ENV_FILE=%{gtkdir}/share/gtk3-common/gtk3-common-env.sh \
  -DMOZC_GTK_LIBPATH=%{gtkdir}/lib:/opt/freeware/lib/pthread/ppc64:/opt/freeware/lib:/opt/freeware/lib64:/usr/lib:/lib \
  -DCMAKE_C_COMPILER=%{llvm}/bin/clang -DCMAKE_CXX_COMPILER=%{llvm}/bin/clang++ \
  -DCMAKE_AR=%{llvm}/bin/llvm-ar -DCMAKE_RANLIB=%{llvm}/bin/llvm-ranlib \
  -DCMAKE_C_FLAGS="-m64 $MAP" \
  -DCMAKE_CXX_FLAGS="-m64 $MAP -D__LIBC_NO_CPP_MATH_OVERLOADS__ -nostdinc++ -isystem %{libcxx}/include/c++/v1" \
  -DCMAKE_EXE_LINKER_FLAGS="-Wl,-bbigtoc -Wl,-blibpath:/usr/lib:/lib $CXXLIBS" \
  -DCMAKE_MODULE_LINKER_FLAGS="-Wl,-bbigtoc -L$GTK/lib -Wl,-blibpath:/usr/lib:/lib $CXXLIBS"
nice -n 20 ninja -C work -j %{jobs}

%install
rm -rf %{buildroot}
D=%{buildroot}%{appdir}
export PATH=/opt/freeware/bin:/usr/bin:/usr/sbin:/sbin
DESTDIR=%{buildroot} cmake --install work
for f in mozc_server mozc_emacs_helper mozc_aix_smoke_test mozc_tool.bin gtk-3.0/im-mozc.so; do
  /usr/bin/strip -X64 $D/$f
done
mkdir -p $D/doc
cp %{SOURCE1} mozc/aix/smoke_test_expected.txt $D/doc/
# Xfce and PCManFM look for menu entries only in directories that have this file.
: > $D/share/applications/.unofficial-rpm
find $D -type d -exec chmod 755 {} \;
find $D -type f -exec chmod 644 {} \;
chmod 755 $D/mozc_server $D/mozc_emacs_helper $D/mozc_aix_smoke_test \
  $D/mozc_tool $D/mozc_tool.bin $D/gtk-3.0/im-mozc.so
# Programs that use gtk3-common find the module without GTK_IM_MODULE_FILE.
mkdir -p %{buildroot}$(dirname %{immodule})
ln -s %{appdir}/gtk-3.0/im-mozc.so %{buildroot}%{immodule}

%clean
rm -rf %{buildroot}

%post
if [ -x %{gtkdir}/bin/gtk3-common-update-immodules ]; then
  %{gtkdir}/bin/gtk3-common-update-immodules || :
fi

%postun
if [ "$1" = 0 ] && [ -x %{gtkdir}/bin/gtk3-common-update-immodules ]; then
  %{gtkdir}/bin/gtk3-common-update-immodules || :
fi

%files
%defattr(-,root,system,-)
%{appdir}
%{immodule}

%changelog
* Mon Dec 28 2026 Unofficial build - 3.35.6354-3
- Build from the published source
- Correct and complete the license notices

* Sat Dec 26 2026 Unofficial build - 3.35.6354-2
- Add desktop menu entries and icons
- Start the server when the settings are opened

* Sat Dec 26 2026 Unofficial build - 3.35.6354-1
- First package
