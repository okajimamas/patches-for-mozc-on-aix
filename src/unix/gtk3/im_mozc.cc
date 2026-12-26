// Copyright 2026 okajimamas
// SPDX-License-Identifier: BSD-3-Clause

// Input method module for GTK 3 that talks to mozc_server directly.
//
// This is for the platforms where neither IBus nor Fcitx is available, such as
// AIX. Set GTK_IM_MODULE=mozc to use it.
//
// Keys: Zenkaku/Hankaku and Ctrl+Space toggle the input method. While it is on,
// Ctrl+F7 registers a word and Ctrl+F12 opens the settings, like ATOK.

#include <gdk/gdk.h>
#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include <gtk/gtkimmodule.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "base/run_level.h"
#include "base/system_util.h"
#include "client/client.h"
#include "client/client_interface.h"
#include "protocol/candidate_window.pb.h"
#include "protocol/commands.pb.h"
#include "protocol/config.pb.h"
#include "unix/gtk3/candidate_window.h"
#include "unix/gtk3/key_translator.h"
#include "unix/gtk3/mode_indicator.h"

namespace mozc::gtk3 {
namespace {

using ::mozc::commands::Output;
using ::mozc::commands::Preedit;
using ::mozc::commands::SessionCommand;

constexpr absl::Duration kSyncDataInterval = absl::Minutes(5);

// The connection to mozc_server and the state of the input method, which are
// shared by all the input contexts in the process.
class Engine {
 public:
  static Engine& Get() {
    static Engine* engine = new Engine();  // Never destroyed.
    return *engine;
  }

  bool SendKey(commands::KeyEvent key, const commands::Context& context,
               Output* output) {
    if (!available_) {
      return false;
    }
    if (!activated_ && !client_->IsDirectModeCommand(key)) {
      return false;
    }
    key.set_activated(activated_);
    key.set_mode(mode_);
    return client_->SendKeyWithContext(key, context, output) &&
           UpdateStatus(*output);
  }

  bool SendCommand(const SessionCommand& command, Output* output) {
    return available_ && client_->SendCommand(command, output) &&
           UpdateStatus(*output);
  }

  void SyncData() {
    const absl::Time now = absl::Now();
    if (now - last_sync_time_ >= kSyncDataInterval) {
      client_->SyncData();
      last_sync_time_ = now;
    }
  }

  // False if mozc_server refuses to run for this user, namely root.
  bool available() const { return available_; }
  bool activated() const { return activated_; }
  // DIRECT if the input method is off.
  commands::CompositionMode mode() const {
    return activated_ ? mode_ : commands::DIRECT;
  }

  // Loads the settings, which mozc_tool may have changed.
  void UpdateConfig() {
    config::Config config;
    if (available_ && client_->GetConfig(&config)) {
      uses_mode_indicator_ = config.use_mode_indicator();
      kana_input_ = config.preedit_method() == config::Config::KANA;
    }
  }
  bool uses_mode_indicator() const { return uses_mode_indicator_; }
  bool kana_input() const { return kana_input_; }

 private:
  Engine() : client_(client::ClientFactory::NewClient()) {
    // There is no mozc_tool, which shows the dialog.
    client_->set_suppress_error_dialog(true);
    commands::Capability capability;
    capability.set_text_deletion(
        commands::Capability::DELETE_PRECEDING_TEXT);
    client_->set_client_capability(capability);
    if (!available_) {
      g_printerr("Mozc is not available for root. "
                 "Run the application as an ordinary user.\n");
    }
  }

  bool UpdateStatus(const Output& output) {
    if (output.has_status()) {
      activated_ = output.status().activated();
      mode_ = output.status().has_comeback_mode()
                  ? output.status().comeback_mode()
                  : output.status().mode();
    }
    return true;
  }

  std::unique_ptr<client::ClientInterface> client_;
  const bool available_ = RunLevel::IsValidClientRunLevel();
  bool uses_mode_indicator_ = true;
  bool kana_input_ = false;
  bool activated_ = false;
  commands::CompositionMode mode_ = commands::HIRAGANA;
  absl::Time last_sync_time_ = absl::Now();
};

// Launches the settings or the user dictionary, which is another process.
void LaunchTool(const char* mode) {
  const std::string path = SystemUtil::GetToolPath();
  const std::string option = std::string("--mode=") + mode;
  char* argv[] = {const_cast<char*>(path.c_str()),
                  const_cast<char*>(option.c_str()), nullptr};
  // Applications may have their own version of GTK in the library path.
  gchar** environment = g_get_environ();
  environment = g_environ_unsetenv(environment, "LIBPATH");
  environment = g_environ_unsetenv(environment, "LD_LIBRARY_PATH");
  GError* error = nullptr;
  if (!g_spawn_async(nullptr, argv, environment, G_SPAWN_DEFAULT, nullptr,
                     nullptr, nullptr, &error)) {
    g_printerr("Mozc: %s\n", error->message);
    g_error_free(error);
  }
  g_strfreev(environment);
}

struct PreeditSegment {
  int start = 0;  // In bytes.
  int end = 0;    // In bytes.
  bool highlighted = false;
};

}  // namespace

// Keeps the object alive, since the signal handlers may release it.
class ScopedRef {
 public:
  explicit ScopedRef(gpointer object) : object_(g_object_ref(object)) {}
  ~ScopedRef() { g_object_unref(object_); }
  ScopedRef(const ScopedRef&) = delete;
  ScopedRef& operator=(const ScopedRef&) = delete;

 private:
  const gpointer object_;
};

// The C++ part of the input context.
class Context {
 public:
  explicit Context(GtkIMContext* im) : im_(im) {}
  ~Context() { SetClientWindow(nullptr); }

  void SetClientWindow(GdkWindow* window) {
    if (window != nullptr) {
      g_object_ref(window);
    }
    if (client_window_ != nullptr) {
      g_object_unref(client_window_);
    }
    client_window_ = window;
    if (window == nullptr) {
      candidate_window_.reset();
      mode_indicator_.reset();
    }
  }

  void SetCursorLocation(const GdkRectangle& area) {
    cursor_area_ = area;
    if (candidate_window_ != nullptr) {
      candidate_window_->MoveTo(client_window_, cursor_area_);
    }
  }

  void SetUsePreedit(bool use_preedit) { use_preedit_ = use_preedit; }

  bool FilterKey(const GdkEventKey& event) {
    if (event.type != GDK_KEY_PRESS) {
      return false;
    }
    if (IsPassword()) {
      return CommitCharacter(event);
    }
    if (mode_indicator_ != nullptr) {
      mode_indicator_->Hide();
    }
    Engine& engine = Engine::Get();
    if (engine.available() && IsToggleKey(event.keyval, event.state)) {
      Toggle();
      engine.UpdateConfig();
      ShowMode();
      return true;
    }
    if (engine.activated() && preedit_.empty()) {
      if (const char* tool = GetToolForKey(event.keyval, event.state);
          tool != nullptr) {
        LaunchTool(tool);
        return true;
      }
    }
    const commands::CompositionMode old_mode = engine.mode();
    commands::KeyEvent key;
    Output output;
    if (TranslateKey(event.keyval, event.state, engine.kana_input(), &key) &&
        engine.SendKey(key, GetSurroundingText(), &output)) {
      Update(output);
      if (engine.mode() != old_mode) {
        ShowMode();
      }
      if (output.consumed()) {
        return true;
      }
    }
    return CommitCharacter(event);
  }

  void FocusIn() {
    if (Engine::Get().activated()) {
      Engine::Get().UpdateConfig();
    }
  }

  void FocusOut() {
    Reset();
    if (mode_indicator_ != nullptr) {
      mode_indicator_->Hide();
    }
    if (Engine::Get().activated()) {
      Engine::Get().SyncData();
    }
  }

  // Applications call this before they move the cursor or the focus, such as by
  // a mouse click. So commits the text being composed instead of losing it.
  void Reset() {
    if (committing_) {
      reset_while_committing_ = true;
      return;
    }
    if (preedit_.empty() && candidate_window_ == nullptr) {
      return;
    }
    SessionCommand command;
    command.set_type(SessionCommand::SUBMIT);
    Output output;
    const bool submitted = Engine::Get().SendCommand(command, &output);
    candidate_window_.reset();
    Commit(submitted && output.has_result() ? output.result().value()
                                            : preedit_);
    SetPreedit(Preedit());
  }

  void SelectCandidate(int32_t id) {
    const ScopedRef ref(im_);
    SessionCommand command;
    command.set_type(SessionCommand::SELECT_CANDIDATE);
    command.set_id(id);
    Output output;
    if (Engine::Get().SendCommand(command, &output)) {
      Update(output);
    }
  }

  void GetPreedit(gchar** text, PangoAttrList** attributes,
                  gint* cursor) const {
    if (text != nullptr) {
      *text = g_strdup(use_preedit_ ? preedit_.c_str() : "");
    }
    if (cursor != nullptr) {
      *cursor = use_preedit_ ? cursor_ : 0;
    }
    if (attributes == nullptr) {
      return;
    }
    *attributes = pango_attr_list_new();
    if (!use_preedit_) {
      return;
    }
    const auto add = [&](PangoAttribute* attribute,
                         const PreeditSegment& segment) {
      attribute->start_index = segment.start;
      attribute->end_index = segment.end;
      pango_attr_list_insert(*attributes, attribute);
    };
    for (const PreeditSegment& segment : segments_) {
      add(pango_attr_underline_new(PANGO_UNDERLINE_SINGLE), segment);
      if (segment.highlighted) {
        add(pango_attr_background_new(0xD1D1, 0xEAEA, 0xFFFF), segment);
        add(pango_attr_foreground_new(0, 0, 0), segment);
      }
    }
  }

 private:
  void ShowMode() {
    if (client_window_ == nullptr || !Engine::Get().uses_mode_indicator()) {
      return;
    }
    if (mode_indicator_ == nullptr) {
      mode_indicator_ = std::make_unique<ModeIndicator>();
    }
    mode_indicator_->Show(Engine::Get().mode(), client_window_, cursor_area_);
  }

  void Toggle() {
    SessionCommand command;
    if (Engine::Get().activated()) {
      FocusOut();  // Commits the preedit.
      command.set_type(SessionCommand::TURN_OFF_IME);
    } else {
      command.set_type(SessionCommand::TURN_ON_IME);
      command.set_composition_mode(commands::HIRAGANA);
    }
    Output output;
    if (Engine::Get().SendCommand(command, &output)) {
      Update(output);
    }
  }

  bool IsPassword() const {
    GtkInputPurpose purpose = GTK_INPUT_PURPOSE_FREE_FORM;
    g_object_get(im_, "input-purpose", &purpose, nullptr);
    return purpose == GTK_INPUT_PURPOSE_PASSWORD ||
           purpose == GTK_INPUT_PURPOSE_PIN;
  }

  // GTK widgets expect that the input method inserts the ordinary characters.
  bool CommitCharacter(const GdkEventKey& event) {
    constexpr guint kModifiers = GDK_CONTROL_MASK | GDK_MOD1_MASK |
                                 GDK_SUPER_MASK | GDK_HYPER_MASK |
                                 GDK_META_MASK;
    const gunichar character = gdk_keyval_to_unicode(event.keyval);
    if ((event.state & kModifiers) != 0 || character == 0 ||
        g_unichar_iscntrl(character)) {
      return false;
    }
    char utf8[7] = {};
    g_unichar_to_utf8(character, utf8);
    Commit(utf8);
    return true;
  }

  commands::Context GetSurroundingText() const {
    commands::Context context;
    gchar* text = nullptr;
    gint cursor = 0;
    if (gtk_im_context_get_surrounding(im_, &text, &cursor)) {
      if (text != nullptr && cursor >= 0 &&
          static_cast<size_t>(cursor) <= strlen(text)) {
        context.set_preceding_text(std::string(text, cursor));
        context.set_following_text(std::string(text + cursor));
      }
      g_free(text);
    }
    return context;
  }

  void Update(const Output& output) {
    if (output.has_deletion_range() && output.deletion_range().offset() < 0) {
      gtk_im_context_delete_surrounding(im_, output.deletion_range().offset(),
                                        output.deletion_range().length());
    }
    if (output.has_result()) {
      if (!Commit(output.result().value())) {
        // The application has reset the context. Drops the rest of the text.
        SessionCommand command;
        command.set_type(SessionCommand::REVERT);
        Output revert_output;
        Engine::Get().SendCommand(command, &revert_output);
        candidate_window_.reset();
        SetPreedit(Preedit());
        return;
      }
    }
    SetPreedit(output.preedit());
    UpdateCandidateWindow(output);
    if (output.callback().session_command().type() == SessionCommand::UNDO) {
      SessionCommand command;
      command.set_type(SessionCommand::UNDO);
      Output undo_output;
      if (Engine::Get().SendCommand(command, &undo_output)) {
        Update(undo_output);  // Never contains a callback.
      }
    }
  }

  // Returns false if the application called Reset() in the signal handlers.
  bool Commit(const std::string& text) {
    committing_ = true;
    reset_while_committing_ = false;
    if (!text.empty()) {
      g_signal_emit_by_name(im_, "commit", text.c_str());
    }
    committing_ = false;
    return !reset_while_committing_;
  }

  void SetPreedit(const Preedit& preedit) {
    const bool was_empty = preedit_.empty();
    preedit_.clear();
    segments_.clear();
    for (const Preedit::Segment& segment : preedit.segment()) {
      const int start = static_cast<int>(preedit_.size());
      preedit_ += segment.value();
      segments_.push_back(
          {start, static_cast<int>(preedit_.size()),
           segment.annotation() == Preedit::Segment::HIGHLIGHT});
    }
    cursor_ = static_cast<int>(preedit.has_highlighted_position()
                                   ? preedit.highlighted_position()
                                   : preedit.cursor());
    if (was_empty && preedit_.empty()) {
      return;
    }
    if (was_empty) {
      g_signal_emit_by_name(im_, "preedit-start");
    }
    g_signal_emit_by_name(im_, "preedit-changed");
    if (preedit_.empty()) {
      g_signal_emit_by_name(im_, "preedit-end");
    }
  }

  void UpdateCandidateWindow(const Output& output) {
    if (output.candidate_window().candidate_size() == 0 ||
        client_window_ == nullptr) {
      candidate_window_.reset();
      return;
    }
    if (candidate_window_ == nullptr) {
      candidate_window_ = std::make_unique<CandidateWindow>(
          [this](int32_t id) { SelectCandidate(id); });
    }
    candidate_window_->Update(output.candidate_window());
    candidate_window_->MoveTo(client_window_, cursor_area_);
  }

  GtkIMContext* const im_;
  GdkWindow* client_window_ = nullptr;
  GdkRectangle cursor_area_ = {};
  bool use_preedit_ = true;
  std::string preedit_;
  std::vector<PreeditSegment> segments_;
  int cursor_ = 0;  // In characters.
  std::unique_ptr<CandidateWindow> candidate_window_;
  std::unique_ptr<ModeIndicator> mode_indicator_;
  bool committing_ = false;
  bool reset_while_committing_ = false;
};

}  // namespace mozc::gtk3

// GObject boilerplate. The type is dynamic since it is in a loadable module.

struct MozcImContext {
  GtkIMContext parent;
  mozc::gtk3::Context* context;
};

struct MozcImContextClass {
  GtkIMContextClass parent_class;
};

G_DEFINE_DYNAMIC_TYPE(MozcImContext, mozc_im_context, GTK_TYPE_IM_CONTEXT)

static mozc::gtk3::Context* GetContext(GtkIMContext* im) {
  return reinterpret_cast<MozcImContext*>(im)->context;
}

static void mozc_im_context_init(MozcImContext* self) {
  self->context = new mozc::gtk3::Context(GTK_IM_CONTEXT(self));
}

static void mozc_im_context_finalize(GObject* object) {
  delete reinterpret_cast<MozcImContext*>(object)->context;
  G_OBJECT_CLASS(mozc_im_context_parent_class)->finalize(object);
}

static void mozc_im_context_class_init(MozcImContextClass* klass) {
  G_OBJECT_CLASS(klass)->finalize = mozc_im_context_finalize;
  GtkIMContextClass* im = GTK_IM_CONTEXT_CLASS(klass);
  im->set_client_window = [](GtkIMContext* c, GdkWindow* window) {
    GetContext(c)->SetClientWindow(window);
  };
  im->filter_keypress = [](GtkIMContext* c, GdkEventKey* event) -> gboolean {
    const mozc::gtk3::ScopedRef ref(c);
    return GetContext(c)->FilterKey(*event);
  };
  im->focus_in = [](GtkIMContext* c) { GetContext(c)->FocusIn(); };
  im->focus_out = [](GtkIMContext* c) {
    const mozc::gtk3::ScopedRef ref(c);
    GetContext(c)->FocusOut();
  };
  im->reset = [](GtkIMContext* c) {
    const mozc::gtk3::ScopedRef ref(c);
    GetContext(c)->Reset();
  };
  im->set_cursor_location = [](GtkIMContext* c, GdkRectangle* area) {
    GetContext(c)->SetCursorLocation(*area);
  };
  im->set_use_preedit = [](GtkIMContext* c, gboolean use_preedit) {
    GetContext(c)->SetUsePreedit(use_preedit);
  };
  im->get_preedit_string = [](GtkIMContext* c, gchar** text,
                              PangoAttrList** attributes, gint* cursor) {
    GetContext(c)->GetPreedit(text, attributes, cursor);
  };
}

static void mozc_im_context_class_finalize(MozcImContextClass* klass) {}

#define MOZC_EXPORT extern "C" __attribute__((visibility("default")))

MOZC_EXPORT void im_module_init(GTypeModule* module) {
  // Protocol buffers and the client cannot be unloaded safely.
  g_type_module_use(module);
  mozc_im_context_register_type(module);
}

MOZC_EXPORT void im_module_exit() {}

MOZC_EXPORT void im_module_list(const GtkIMContextInfo*** contexts,
                                int* num_contexts) {
  // Not enabled by default for any locale. Use GTK_IM_MODULE=mozc.
  static const GtkIMContextInfo kInfo = {"mozc", "Mozc (Japanese)", "mozc", "",
                                         ""};
  static const GtkIMContextInfo* kInfoList[] = {&kInfo};
  *contexts = kInfoList;
  *num_contexts = 1;
}

MOZC_EXPORT GtkIMContext* im_module_create(const gchar* context_id) {
  if (g_strcmp0(context_id, "mozc") != 0) {
    return nullptr;
  }
  return GTK_IM_CONTEXT(g_object_new(mozc_im_context_get_type(), nullptr));
}
