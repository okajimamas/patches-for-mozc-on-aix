// Copyright 2026 okajimamas
// SPDX-License-Identifier: BSD-3-Clause

#ifndef MOZC_UNIX_GTK3_KEY_TRANSLATOR_H_
#define MOZC_UNIX_GTK3_KEY_TRANSLATOR_H_

#include <glib.h>

#include "protocol/commands.pb.h"

namespace mozc::gtk3 {

// Converts a key event of GDK to that of Mozc. Returns false if Mozc does not
// handle the key. Adds the kana on the key if `kana_input` is true.
bool TranslateKey(guint keyval, guint state, bool kana_input,
                  commands::KeyEvent* event);

// Returns true if the key toggles the input method.
bool IsToggleKey(guint keyval, guint state);

// Returns the mode of mozc_tool that the key opens, or nullptr.
const char* GetToolForKey(guint keyval, guint state);

}  // namespace mozc::gtk3

#endif  // MOZC_UNIX_GTK3_KEY_TRANSLATOR_H_
