# Third-party software

The files in this repository are under the [3-Clause BSD License](LICENSE), Copyright 2026
okajimamas, except for the parts of others below. Claude Code (Anthropic) wrote them, directed by
okajimamas.

| Files | Origin | License |
|---|---|---|
| `patches/*.patch` | Changes to Mozc. The quoted lines are from Mozc | [BSD-3-Clause](licenses/mozc.txt), Copyright 2010-2021, Google Inc. The changes are under the license of this repository |
| `src/unix/gtk3/key_translator.cc` | Based on `unix/ibus/key_translator.cc` of Mozc. The table for kana input is copied from it | BSD-3-Clause, Copyright 2010-2021, Google Inc., see the file |
| `src/aix/third_party.patch` | Changes to Abseil and Protocol Buffers. The quoted lines are from them | Abseil: [Apache-2.0](licenses/abseil-cpp.txt), Copyright 2019 The Abseil Authors. Protocol Buffers: [BSD-3-Clause](licenses/protobuf.txt), Copyright 2008 Google Inc. |
| `src/aix/smoke_test_expected.txt` | Output of the conversion test. The words in it come from the dictionary and the other data of Mozc | [The licenses of Mozc and its dictionary](licenses/mozc.txt) |
| `src/aix/licenses/libcxx.txt`, `unicode.txt` | License texts of LLVM and Unicode, for the packages | |

The source tree that `scripts/prepare-source.sh` creates, and what you build from it, also
contain the software and the data below. Their licenses are copied to `licenses` in the source tree
and to `/opt/mozc/licenses` in the package. Keep them when you distribute these.

| Name | License |
|---|---|
| Mozc | BSD-3-Clause |
| IPAdic (part of the Mozc dictionary) | NAIST-2003 and the terms of ICOT Free Software |
| Okinawa dictionary (part of the Mozc dictionary) | Public domain |
| Tamachi Phonetic Kanji Alphabet | MIT |
| Postal codes of Japan Post | Japan Post claims no copyright and allows free distribution |
| Japanese Usage Dictionary | BSD-2-Clause |
| Unicode CLDR 49 (emoji data) | Unicode-3.0, Copyright 2001-2026 Unicode, Inc. |
| Abseil | Apache-2.0 |
| Protocol Buffers, utf8_range | BSD-3-Clause, MIT |
| LLVM libc++, libc++abi and libunwind (linked statically on AIX) | Apache-2.0 WITH LLVM-exception |

The icons in the package are the ones in the Mozc repository. They are not copied to this
repository.
