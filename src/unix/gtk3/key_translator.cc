// Copyright 2026 okajimamas
//
// This is based on unix/ibus/key_translator.cc of Mozc. The table for kana input
// and its comments are copied from there:
//
// Copyright 2010-2021, Google Inc.
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are
// met:
//
//     * Redistributions of source code must retain the above copyright
// notice, this list of conditions and the following disclaimer.
//     * Redistributions in binary form must reproduce the above
// copyright notice, this list of conditions and the following disclaimer
// in the documentation and/or other materials provided with the
// distribution.
//     * Neither the name of Google Inc. nor the names of its
// contributors may be used to endorse or promote products derived from
// this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
// OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
// LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
// DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
// THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
// (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#include "unix/gtk3/key_translator.h"

#include <gdk/gdk.h>
#include <gdk/gdkkeysyms.h>

#include <optional>
#include <string>
#include <tuple>

#include "absl/strings/string_view.h"
#include "base/container/flat_map.h"
#include "protocol/commands.pb.h"

namespace mozc::gtk3 {
namespace {

using ::mozc::commands::KeyEvent;

std::optional<KeyEvent::SpecialKey> ToSpecialKey(guint keyval) {
  if (GDK_KEY_F1 <= keyval && keyval <= GDK_KEY_F24) {
    return static_cast<KeyEvent::SpecialKey>(KeyEvent::F1 +
                                             (keyval - GDK_KEY_F1));
  }
  if (GDK_KEY_KP_0 <= keyval && keyval <= GDK_KEY_KP_9) {
    return static_cast<KeyEvent::SpecialKey>(KeyEvent::NUMPAD0 +
                                             (keyval - GDK_KEY_KP_0));
  }
  switch (keyval) {
    case GDK_KEY_space:
    case GDK_KEY_KP_Space:
      return KeyEvent::SPACE;
    case GDK_KEY_Return:
    case GDK_KEY_KP_Enter:
      return KeyEvent::ENTER;
    case GDK_KEY_Left:
    case GDK_KEY_KP_Left:
      return KeyEvent::LEFT;
    case GDK_KEY_Right:
    case GDK_KEY_KP_Right:
      return KeyEvent::RIGHT;
    case GDK_KEY_Up:
    case GDK_KEY_KP_Up:
      return KeyEvent::UP;
    case GDK_KEY_Down:
    case GDK_KEY_KP_Down:
      return KeyEvent::DOWN;
    case GDK_KEY_Escape:
      return KeyEvent::ESCAPE;
    case GDK_KEY_Delete:
    case GDK_KEY_KP_Delete:
      return KeyEvent::DEL;
    case GDK_KEY_BackSpace:
      return KeyEvent::BACKSPACE;
    case GDK_KEY_Insert:
    case GDK_KEY_KP_Insert:
      return KeyEvent::INSERT;
    case GDK_KEY_Home:
    case GDK_KEY_KP_Home:
      return KeyEvent::HOME;
    case GDK_KEY_End:
    case GDK_KEY_KP_End:
      return KeyEvent::END;
    case GDK_KEY_Page_Up:
    case GDK_KEY_KP_Page_Up:
      return KeyEvent::PAGE_UP;
    case GDK_KEY_Page_Down:
    case GDK_KEY_KP_Page_Down:
      return KeyEvent::PAGE_DOWN;
    case GDK_KEY_Tab:
    case GDK_KEY_KP_Tab:
    case GDK_KEY_ISO_Left_Tab:
      return KeyEvent::TAB;
    case GDK_KEY_Henkan:
      return KeyEvent::HENKAN;
    case GDK_KEY_Muhenkan:
      return KeyEvent::MUHENKAN;
    case GDK_KEY_Hiragana:
    case GDK_KEY_Hiragana_Katakana:
      return KeyEvent::KANA;
    case GDK_KEY_Katakana:
      return KeyEvent::KATAKANA;
    case GDK_KEY_Eisu_toggle:
      return KeyEvent::EISU;
    case GDK_KEY_Hangul:
      return KeyEvent::ON;
    case GDK_KEY_Hangul_Hanja:
      return KeyEvent::OFF;
    case GDK_KEY_KP_Equal:
      return KeyEvent::EQUALS;
    case GDK_KEY_KP_Multiply:
      return KeyEvent::MULTIPLY;
    case GDK_KEY_KP_Add:
      return KeyEvent::ADD;
    case GDK_KEY_KP_Separator:
      return KeyEvent::SEPARATOR;
    case GDK_KEY_KP_Subtract:
      return KeyEvent::SUBTRACT;
    case GDK_KEY_KP_Decimal:
      return KeyEvent::DECIMAL;
    case GDK_KEY_KP_Divide:
      return KeyEvent::DIVIDE;
    default:
      return std::nullopt;
  }
}

struct Kana {
  absl::string_view non_shift;
  absl::string_view shift;

  constexpr bool operator<(const Kana& other) const {
    return std::tie(non_shift, shift) < std::tie(other.non_shift, other.shift);
  }
};

// The characters of the JIS keyboard for the kana input, which is the same as
// kKanaJpMap in unix/ibus/key_translator.cc.
constexpr auto kKanaJpMap = CreateFlatMap<guint, Kana>({
    {'1', {"ぬ", "ぬ"}},
    {'!', {"ぬ", "ぬ"}},
    {'2', {"ふ", "ふ"}},
    {'\"', {"ふ", "ふ"}},
    {'3', {"あ", "ぁ"}},
    {'#', {"あ", "ぁ"}},
    {'4', {"う", "ぅ"}},
    {'$', {"う", "ぅ"}},
    {'5', {"え", "ぇ"}},
    {'%', {"え", "ぇ"}},
    {'6', {"お", "ぉ"}},
    {'&', {"お", "ぉ"}},
    {'7', {"や", "ゃ"}},
    {'\'', {"や", "ゃ"}},
    {'8', {"ゆ", "ゅ"}},
    {'(', {"ゆ", "ゅ"}},
    {'9', {"よ", "ょ"}},
    {')', {"よ", "ょ"}},
    {'0', {"わ", "を"}},
    {'-', {"ほ", "ほ"}},
    {'=', {"ほ", "ほ"}},
    {'^', {"へ", "を"}},
    {'~', {"へ", "を"}},
    {'|', {"ー", "ー"}},
    {'q', {"た", "た"}},
    {'Q', {"た", "た"}},
    {'w', {"て", "て"}},
    {'W', {"て", "て"}},
    {'e', {"い", "ぃ"}},
    {'E', {"い", "ぃ"}},
    {'r', {"す", "す"}},
    {'R', {"す", "す"}},
    {'t', {"か", "か"}},
    {'T', {"か", "か"}},
    {'y', {"ん", "ん"}},
    {'Y', {"ん", "ん"}},
    {'u', {"な", "な"}},
    {'U', {"な", "な"}},
    {'i', {"に", "に"}},
    {'I', {"に", "に"}},
    {'o', {"ら", "ら"}},
    {'O', {"ら", "ら"}},
    {'p', {"せ", "せ"}},
    {'P', {"せ", "せ"}},
    {'@', {"゛", "゛"}},
    {'`', {"゛", "゛"}},
    {'[', {"゜", "「"}},
    {'{', {"゜", "「"}},
    {'a', {"ち", "ち"}},
    {'A', {"ち", "ち"}},
    {'s', {"と", "と"}},
    {'S', {"と", "と"}},
    {'d', {"し", "し"}},
    {'D', {"し", "し"}},
    {'f', {"は", "は"}},
    {'F', {"は", "は"}},
    {'g', {"き", "き"}},
    {'G', {"き", "き"}},
    {'h', {"く", "く"}},
    {'H', {"く", "く"}},
    {'j', {"ま", "ま"}},
    {'J', {"ま", "ま"}},
    {'k', {"の", "の"}},
    {'K', {"の", "の"}},
    {'l', {"り", "り"}},
    {'L', {"り", "り"}},
    {';', {"れ", "れ"}},
    {'+', {"れ", "れ"}},
    {':', {"け", "け"}},
    {'*', {"け", "け"}},
    {']', {"む", "」"}},
    {'}', {"む", "」"}},
    {'z', {"つ", "っ"}},
    {'Z', {"つ", "っ"}},
    {'x', {"さ", "さ"}},
    {'X', {"さ", "さ"}},
    {'c', {"そ", "そ"}},
    {'C', {"そ", "そ"}},
    {'v', {"ひ", "ひ"}},
    {'V', {"ひ", "ひ"}},
    {'b', {"こ", "こ"}},
    {'B', {"こ", "こ"}},
    {'n', {"み", "み"}},
    {'N', {"み", "み"}},
    {'m', {"も", "も"}},
    {'M', {"も", "も"}},
    {',', {"ね", "、"}},
    {'<', {"ね", "、"}},
    {'.', {"る", "。"}},
    {'>', {"る", "。"}},
    {'/', {"め", "・"}},
    {'?', {"め", "・"}},
    {'_', {"ろ", "ろ"}},
    // A backslash is handled in a special way because it is input by
    // two different keys (the one next to Backslash and the one next
    // to Right Shift).
    {'\\', {"ろ", "ろ"}},
    {U'¥', {"ー", "ー"}},  // U+00A5
});

constexpr guint kModifiers =
    GDK_SHIFT_MASK | GDK_CONTROL_MASK | GDK_MOD1_MASK;

}  // namespace

bool TranslateKey(guint keyval, guint state, bool kana_input,
                  KeyEvent* event) {
  event->Clear();
  const bool ctrl = state & GDK_CONTROL_MASK;
  const bool alt = state & GDK_MOD1_MASK;
  if ((state & GDK_SHIFT_MASK) && keyval == GDK_KEY_Hiragana_Katakana) {
    state &= ~GDK_SHIFT_MASK;
    keyval = GDK_KEY_Katakana;
  }

  if (keyval == GDK_KEY_yen) {
    keyval = kana_input ? U'¥' : '\\';  // U+00A5
  }

  bool printable = false;
  if (GDK_KEY_exclam <= keyval && keyval <= GDK_KEY_asciitilde) {
    event->set_key_code(keyval);
    if (state & GDK_LOCK_MASK) {
      event->add_modifier_keys(KeyEvent::CAPS);
    }
    printable = !ctrl && !alt;
  } else if (const auto special_key = ToSpecialKey(keyval);
             special_key.has_value()) {
    event->set_special_key(*special_key);
  } else if (keyval == U'¥') {
    event->set_key_code('\\');
    printable = !ctrl && !alt;
  } else {
    return false;
  }
  if (kana_input && printable) {
    if (const Kana* kana = kKanaJpMap.FindOrNull(keyval); kana != nullptr) {
      event->set_key_string(std::string(
          (state & GDK_SHIFT_MASK) ? kana->shift : kana->non_shift));
    }
  }
  // The shift key is already reflected in the key code of a printable key.
  if ((state & GDK_SHIFT_MASK) && !printable) {
    event->add_modifier_keys(KeyEvent::SHIFT);
  }
  if (ctrl) {
    event->add_modifier_keys(KeyEvent::CTRL);
  }
  if (alt) {
    event->add_modifier_keys(KeyEvent::ALT);
  }
  return true;
}

bool IsToggleKey(guint keyval, guint state) {
  switch (keyval) {
    case GDK_KEY_Zenkaku_Hankaku:
    case GDK_KEY_Zenkaku:
    case GDK_KEY_Hankaku:
      return true;
    case GDK_KEY_space:
      return (state & kModifiers) == GDK_CONTROL_MASK;
    default:
      return false;
  }
}

const char* GetToolForKey(guint keyval, guint state) {
  if ((state & kModifiers) != GDK_CONTROL_MASK) {
    return nullptr;
  }
  switch (keyval) {
    case GDK_KEY_F7:
      return "word_register_dialog";
    case GDK_KEY_F12:
      return "config_dialog";
    default:
      return nullptr;
  }
}

}  // namespace mozc::gtk3
