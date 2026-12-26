// Copyright 2026 okajimamas
// SPDX-License-Identifier: BSD-3-Clause

#include <gtk/gtk.h>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "absl/status/status.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "client/client.h"
#include "client/client_interface.h"
#include "client/user_dictionary/user_dictionary_importer.h"
#include "client/user_dictionary/user_dictionary_storage.h"
#include "dictionary/user_dictionary_util.h"
#include "dictionary/user_pos.h"
#include "protocol/user_dictionary_storage.pb.h"
#include "unix/gtk3/mozc_tool.h"

namespace mozc::gtk3 {
namespace {

using ::mozc::user_dictionary::ExtendedErrorCode;
using ::mozc::user_dictionary::UserDictionary;

constexpr char kDefaultDictionaryName[] = "ユーザー辞書 1";

std::string GetErrorMessage(const absl::Status& status) {
  switch (static_cast<ExtendedErrorCode>(status.raw_code())) {
    case ExtendedErrorCode::DICTIONARY_NAME_EMPTY:
      return "辞書の名前を入力してください。";
    case ExtendedErrorCode::DICTIONARY_NAME_TOO_LONG:
      return "辞書の名前が長すぎます。";
    case ExtendedErrorCode::DICTIONARY_NAME_CONTAINS_INVALID_CHARACTER:
      return "辞書の名前に使えない文字があります。";
    case ExtendedErrorCode::DICTIONARY_NAME_DUPLICATED:
      return "同じ名前の辞書があります。";
    case ExtendedErrorCode::DICTIONARY_SIZE_LIMIT_EXCEEDED:
      return "これ以上辞書を作れません。";
    case ExtendedErrorCode::ENTRY_SIZE_LIMIT_EXCEEDED:
    case ExtendedErrorCode::IMPORT_TOO_MANY_WORDS:
      return "この辞書には、これ以上単語を登録できません。";
    case ExtendedErrorCode::READING_EMPTY:
      return "読みを入力してください。";
    case ExtendedErrorCode::READING_TOO_LONG:
      return "読みが長すぎます。";
    case ExtendedErrorCode::READING_CONTAINS_INVALID_CHARACTER:
      return "読みに使えない文字があります。ひらがなで入力してください。";
    case ExtendedErrorCode::WORD_EMPTY:
      return "単語を入力してください。";
    case ExtendedErrorCode::WORD_TOO_LONG:
      return "単語が長すぎます。";
    case ExtendedErrorCode::WORD_CONTAINS_INVALID_CHARACTER:
      return "単語に使えない文字があります。";
    case ExtendedErrorCode::COMMENT_TOO_LONG:
      return "コメントが長すぎます。";
    case ExtendedErrorCode::COMMENT_CONTAINS_INVALID_CHARACTER:
      return "コメントに使えない文字があります。";
    case ExtendedErrorCode::IMPORT_INVALID_ENTRIES:
      return "取り込めない行がありました。ほかの単語は取り込みました。";
    case ExtendedErrorCode::IMPORT_NOT_SUPPORTED:
      return "このファイルの形式には対応していません。";
    default:
      return absl::StrCat("失敗しました。", status.ToString());
  }
}

// The user dictionaries, which are locked while this object is alive.
class Dictionaries {
 public:
  Dictionaries() : client_(client::ClientFactory::NewClient()) {
    client_->set_suppress_error_dialog(true);
  }

  // Shows a message and returns false if the dictionaries are not available.
  bool Open() {
    if (!storage_.Lock()) {
      ShowMessage(nullptr, GTK_MESSAGE_INFO,
                  "辞書の編集か単語の登録の画面がすでに開いています。"
                  "閉じてから、もう一度開いてください。");
      return false;
    }
    if (const absl::Status status = storage_.Load();
        !status.ok() && storage_.Exists().ok()) {
      // Do not go on, or the dictionaries would be overwritten.
      ShowMessage(nullptr, GTK_MESSAGE_ERROR,
                  absl::StrCat("辞書を読み込めませんでした。",
                               status.ToString()));
      return false;
    }
    if (storage_.dictionaries_size() == 0 &&
        !storage_.CreateDictionary(kDefaultDictionaryName).ok()) {
      ShowMessage(nullptr, GTK_MESSAGE_ERROR, "辞書を作れませんでした。");
      return false;
    }
    return true;
  }

  // Saves the dictionaries and lets the running server load them.
  absl::Status Save() {
    absl::Status status = storage_.Save();
    if ((status.ok() || absl::IsResourceExhausted(status)) &&
        client_->PingServer()) {
      client_->Reload();
    }
    return status;
  }

  absl::Status Add(int index, UserDictionary::Entry entry) {
    user_dictionary::SanitizeEntry(&entry);
    if (absl::Status status = user_dictionary::ValidateEntry(entry);
        !status.ok()) {
      return status;
    }
    UserDictionary* dictionary = Get(index);
    if (UserDictionaryStorage::IsDictionaryFull(*dictionary)) {
      return user_dictionary::ToStatus(
          ExtendedErrorCode::ENTRY_SIZE_LIMIT_EXCEEDED);
    }
    *dictionary->add_entries() = std::move(entry);
    if (absl::Status status = Save(); !status.ok()) {
      dictionary->mutable_entries()->RemoveLast();
      return status;
    }
    return absl::OkStatus();
  }

  UserDictionary* Get(int index) {
    return storage_.GetProto().mutable_dictionaries(index);
  }
  UserDictionaryStorage& storage() { return storage_; }

  // Fills the names in the combo box and selects one of them.
  void ShowNames(GtkWidget* combo, int active) {
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(combo));
    for (const UserDictionary& dictionary :
         storage_.GetProto().dictionaries()) {
      gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo),
                                     dictionary.name().c_str());
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(combo), active);
  }

 private:
  UserDictionaryStorage storage_;
  std::unique_ptr<client::ClientInterface> client_;
};

GtkListStore* NewPosModel() {
  GtkListStore* store = gtk_list_store_new(1, G_TYPE_STRING);
  for (int pos = UserDictionary::NOUN; pos <= UserDictionary::PosType_MAX;
       ++pos) {
    const std::string name(dictionary::UserPos::GetStringPosType(
        static_cast<UserDictionary::PosType>(pos)));
    if (!name.empty()) {
      gtk_list_store_insert_with_values(store, nullptr, -1, 0, name.c_str(),
                                        -1);
    }
  }
  return store;
}

// The fields to enter a new word.
class EntryForm {
 public:
  EntryForm() : grid_(gtk_grid_new()) {
    gtk_grid_set_row_spacing(GTK_GRID(grid_), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid_), 8);
    word_ = AddField("単語", 0, gtk_entry_new());
    reading_ = AddField("読み", 1, gtk_entry_new());
    GtkListStore* model = NewPosModel();
    pos_ = AddField("品詞", 2,
                    gtk_combo_box_new_with_model(GTK_TREE_MODEL(model)));
    g_object_unref(model);
    GtkCellRenderer* renderer = gtk_cell_renderer_text_new();
    gtk_cell_layout_pack_start(GTK_CELL_LAYOUT(pos_), renderer, TRUE);
    gtk_cell_layout_add_attribute(GTK_CELL_LAYOUT(pos_), renderer, "text", 0);
    gtk_combo_box_set_id_column(GTK_COMBO_BOX(pos_), 0);
    comment_ = AddField("コメント", 3, gtk_entry_new());
    Clear();
  }

  void Clear() {
    for (GtkWidget* entry : {word_, reading_, comment_}) {
      gtk_entry_set_text(GTK_ENTRY(entry), "");
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(pos_), 0);  // Noun
    gtk_widget_grab_focus(word_);
  }

  UserDictionary::Entry Get() const {
    UserDictionary::Entry entry;
    entry.set_value(gtk_entry_get_text(GTK_ENTRY(word_)));
    entry.set_key(gtk_entry_get_text(GTK_ENTRY(reading_)));
    entry.set_pos(dictionary::UserPos::ToPosType(
        gtk_combo_box_get_active_id(GTK_COMBO_BOX(pos_))));
    entry.set_comment(gtk_entry_get_text(GTK_ENTRY(comment_)));
    return entry;
  }

  GtkWidget* AddField(const char* label, int row, GtkWidget* field) {
    GtkWidget* label_widget = gtk_label_new(label);
    gtk_label_set_xalign(GTK_LABEL(label_widget), 0);
    gtk_grid_attach(GTK_GRID(grid_), label_widget, 0, row, 1, 1);
    gtk_widget_set_hexpand(field, TRUE);
    gtk_grid_attach(GTK_GRID(grid_), field, 1, row, 1, 1);
    return field;
  }

  GtkWidget* widget() { return grid_; }

 private:
  GtkWidget* grid_;
  GtkWidget* word_;
  GtkWidget* reading_;
  GtkWidget* pos_;
  GtkWidget* comment_;
};

// Shows the form. Returns true if a word has been added.
bool RunEntryDialog(GtkWindow* parent, Dictionaries* dictionaries,
                    int dictionary_index) {
  GtkWidget* dialog = gtk_dialog_new();
  gtk_window_set_title(GTK_WINDOW(dialog), "Mozc 単語の登録");
  if (parent != nullptr) {
    gtk_window_set_transient_for(GTK_WINDOW(dialog), parent);
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
  }
  gtk_dialog_add_buttons(GTK_DIALOG(dialog), "キャンセル", GTK_RESPONSE_CANCEL,
                         "登録", GTK_RESPONSE_OK, nullptr);
  EntryForm form;
  gtk_container_set_border_width(GTK_CONTAINER(form.widget()), 16);
  GtkWidget* combo = form.AddField("辞書", 4, gtk_combo_box_text_new());
  dictionaries->ShowNames(combo, dictionary_index);
  gtk_container_add(
      GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog))),
      form.widget());
  gtk_widget_set_size_request(dialog, 420, -1);
  gtk_widget_show_all(dialog);
  bool added = false;
  while (!added && gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK) {
    const absl::Status status = dictionaries->Add(
        gtk_combo_box_get_active(GTK_COMBO_BOX(combo)), form.Get());
    if (status.ok()) {
      added = true;
    } else {
      ShowMessage(GTK_WINDOW(dialog), GTK_MESSAGE_WARNING,
                  GetErrorMessage(status));
    }
  }
  gtk_widget_destroy(dialog);
  return added;
}

// Converts the contents of a file to UTF-8. Returns false if it fails.
bool ReadTextFile(const char* filename, std::string* text) {
  gchar* data = nullptr;
  gsize size = 0;
  if (!g_file_get_contents(filename, &data, &size, nullptr)) {
    return false;
  }
  const char* encoding = nullptr;
  switch (user_dictionary::GuessFileEncodingType(filename)) {
    case user_dictionary::UTF16:
      encoding = "UTF-16";
      break;
    case user_dictionary::SHIFT_JIS:
      encoding = "SHIFT_JIS";
      break;
    default:
      break;
  }
  if (encoding != nullptr) {
    gsize written = 0;
    gchar* converted =
        g_convert(data, size, "UTF-8", encoding, nullptr, &written, nullptr);
    g_free(data);
    if (converted == nullptr) {
      return false;
    }
    data = converted;
    size = written;
  }
  text->assign(data, size);
  g_free(data);
  if (text->starts_with("\xEF\xBB\xBF")) {  // The byte order mark.
    text->erase(0, 3);
  }
  return g_utf8_validate(text->data(), text->size(), nullptr);
}

class DictionaryTool {
 public:
  void Run() {
    if (!dictionaries_.Open()) {
      return;
    }
    window_ = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window_), "Mozc 辞書の編集");
    gtk_window_set_default_size(GTK_WINDOW(window_), 720, 480);
    gtk_container_set_border_width(GTK_CONTAINER(window_), 12);
    g_signal_connect(window_, "destroy", G_CALLBACK(gtk_main_quit), nullptr);
    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_add(GTK_CONTAINER(window_), box);

    GtkWidget* bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(box), bar, FALSE, FALSE, 0);
    combo_ = gtk_combo_box_text_new();
    gtk_box_pack_start(GTK_BOX(bar), combo_, TRUE, TRUE, 0);
    AddButton(bar, "辞書を作る...", G_CALLBACK(OnNewDictionary));
    AddButton(bar, "名前を変える...", G_CALLBACK(OnRenameDictionary));
    AddButton(bar, "辞書を消す...", G_CALLBACK(OnDeleteDictionary));

    GtkWidget* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(scroll),
                                        GTK_SHADOW_IN);
    gtk_box_pack_start(GTK_BOX(box), scroll, TRUE, TRUE, 0);
    store_ = gtk_list_store_new(kNumColumns, G_TYPE_STRING, G_TYPE_STRING,
                                G_TYPE_STRING, G_TYPE_STRING);
    view_ = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store_));
    g_object_unref(store_);
    gtk_tree_selection_set_mode(
        gtk_tree_view_get_selection(GTK_TREE_VIEW(view_)),
        GTK_SELECTION_MULTIPLE);
    gtk_container_add(GTK_CONTAINER(scroll), view_);
    AddColumn("読み", kReading, gtk_cell_renderer_text_new());
    AddColumn("単語", kWord, gtk_cell_renderer_text_new());
    GtkCellRenderer* pos = gtk_cell_renderer_combo_new();
    GtkListStore* pos_model = NewPosModel();
    g_object_set(pos, "model", pos_model, "text-column", 0, "has-entry", FALSE,
                 nullptr);
    g_object_unref(pos_model);
    AddColumn("品詞", kPos, pos);
    AddColumn("コメント", kComment, gtk_cell_renderer_text_new());

    bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(box), bar, FALSE, FALSE, 0);
    AddButton(bar, "単語を追加...", G_CALLBACK(OnAddEntry));
    AddButton(bar, "選んだ単語を消す", G_CALLBACK(OnDeleteEntries));
    AddButton(bar, "ファイルから取り込む...", G_CALLBACK(OnImport));
    AddButton(bar, "ファイルに書き出す...", G_CALLBACK(OnExport));
    status_ = gtk_label_new("");
    gtk_box_pack_end(GTK_BOX(bar), status_, FALSE, FALSE, 0);

    g_signal_connect(combo_, "changed", G_CALLBACK(OnDictionaryChanged), this);
    dictionaries_.ShowNames(combo_, 0);
    gtk_widget_show_all(window_);
    gtk_main();
  }

 private:
  enum Column { kReading, kWord, kPos, kComment, kNumColumns };

  void AddButton(GtkWidget* bar, const char* label, GCallback callback) {
    GtkWidget* button = gtk_button_new_with_label(label);
    g_signal_connect(button, "clicked", callback, this);
    gtk_box_pack_start(GTK_BOX(bar), button, FALSE, FALSE, 0);
  }

  void AddColumn(const char* title, int column, GtkCellRenderer* renderer) {
    g_object_set(renderer, "editable", TRUE, nullptr);
    g_object_set_data(G_OBJECT(renderer), "column", GINT_TO_POINTER(column));
    g_signal_connect(renderer, "edited", G_CALLBACK(OnEdited), this);
    GtkTreeViewColumn* view_column = gtk_tree_view_column_new_with_attributes(
        title, renderer, "text", column, nullptr);
    gtk_tree_view_column_set_resizable(view_column, TRUE);
    gtk_tree_view_column_set_expand(view_column, TRUE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(view_), view_column);
  }

  int index() const { return gtk_combo_box_get_active(GTK_COMBO_BOX(combo_)); }
  UserDictionary* current() { return dictionaries_.Get(index()); }

  void SetRow(GtkTreeIter* iter, const UserDictionary::Entry& entry) {
    const std::string pos(
        dictionary::UserPos::GetStringPosType(entry.pos()));
    gtk_list_store_set(store_, iter, kReading, entry.key().c_str(), kWord,
                       entry.value().c_str(), kPos, pos.c_str(), kComment,
                       entry.comment().c_str(), -1);
  }

  void ShowEntries() {
    // Detach the model, since it is slow to update a visible long list.
    g_object_ref(store_);
    gtk_tree_view_set_model(GTK_TREE_VIEW(view_), nullptr);
    gtk_list_store_clear(store_);
    if (index() >= 0) {
      for (const UserDictionary::Entry& entry : current()->entries()) {
        GtkTreeIter iter;
        gtk_list_store_append(store_, &iter);
        SetRow(&iter, entry);
      }
      gtk_label_set_text(
          GTK_LABEL(status_),
          absl::StrCat(current()->entries_size(), " 語").c_str());
    }
    gtk_tree_view_set_model(GTK_TREE_VIEW(view_), GTK_TREE_MODEL(store_));
    g_object_unref(store_);
  }

  bool ShowIfError(const absl::Status& status) {
    if (status.ok()) {
      return false;
    }
    ShowMessage(GTK_WINDOW(window_), GTK_MESSAGE_WARNING,
                GetErrorMessage(status));
    return true;
  }

  // Returns an empty string if it is canceled.
  std::string AskName(const char* title, const std::string& name) {
    GtkWidget* dialog = gtk_dialog_new_with_buttons(
        title, GTK_WINDOW(window_), GTK_DIALOG_MODAL, "キャンセル",
        GTK_RESPONSE_CANCEL, "OK", GTK_RESPONSE_OK, nullptr);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_OK);
    GtkWidget* entry = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(entry), name.c_str());
    gtk_entry_set_activates_default(GTK_ENTRY(entry), TRUE);
    gtk_widget_set_margin_top(entry, 12);
    gtk_widget_set_margin_bottom(entry, 12);
    gtk_container_add(
        GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog))), entry);
    gtk_widget_set_size_request(dialog, 320, -1);
    gtk_widget_show_all(dialog);
    std::string result;
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK) {
      result = gtk_entry_get_text(GTK_ENTRY(entry));
    }
    gtk_widget_destroy(dialog);
    return result;
  }

  // Returns an empty string if it is canceled.
  std::string AskFile(GtkFileChooserAction action, const char* title,
                      const char* button) {
    GtkWidget* dialog = gtk_file_chooser_dialog_new(
        title, GTK_WINDOW(window_), action, "キャンセル", GTK_RESPONSE_CANCEL,
        button, GTK_RESPONSE_ACCEPT, nullptr);
    gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(dialog),
                                        g_get_home_dir());
    if (action == GTK_FILE_CHOOSER_ACTION_SAVE) {
      gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(dialog),
                                                     TRUE);
      gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dialog),
                                        "mozc-dictionary.txt");
    }
    std::string result;
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
      gchar* name = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
      if (name != nullptr) {
        result = name;
      }
      g_free(name);
    }
    gtk_widget_destroy(dialog);
    return result;
  }

  static DictionaryTool* Self(gpointer data) {
    return static_cast<DictionaryTool*>(data);
  }

  static void OnDictionaryChanged(GtkComboBox* combo, gpointer data) {
    Self(data)->ShowEntries();
  }

  static void OnEdited(GtkCellRendererText* renderer, gchar* path, gchar* text,
                       gpointer data) {
    DictionaryTool* self = Self(data);
    const int row = static_cast<int>(g_ascii_strtoll(path, nullptr, 10));
    if (self->index() < 0 || row >= self->current()->entries_size()) {
      return;
    }
    UserDictionary::Entry entry = self->current()->entries(row);
    switch (GPOINTER_TO_INT(g_object_get_data(G_OBJECT(renderer), "column"))) {
      case kReading:
        entry.set_key(text);
        break;
      case kWord:
        entry.set_value(text);
        break;
      case kPos:
        entry.set_pos(dictionary::UserPos::ToPosType(text));
        break;
      default:
        entry.set_comment(text);
        break;
    }
    user_dictionary::SanitizeEntry(&entry);
    if (self->ShowIfError(user_dictionary::ValidateEntry(entry))) {
      return;
    }
    *self->current()->mutable_entries(row) = entry;
    GtkTreeIter iter;
    if (gtk_tree_model_iter_nth_child(GTK_TREE_MODEL(self->store_), &iter,
                                      nullptr, row)) {
      self->SetRow(&iter, entry);
    }
    self->ShowIfError(self->dictionaries_.Save());
  }

  static void OnAddEntry(GtkButton* button, gpointer data) {
    DictionaryTool* self = Self(data);
    if (RunEntryDialog(GTK_WINDOW(self->window_), &self->dictionaries_,
                       self->index())) {
      self->ShowEntries();
    }
  }

  static void OnDeleteEntries(GtkButton* button, gpointer data) {
    DictionaryTool* self = Self(data);
    GtkTreeSelection* selection =
        gtk_tree_view_get_selection(GTK_TREE_VIEW(self->view_));
    const int count = gtk_tree_selection_count_selected_rows(selection);
    if (count == 0 ||
        !Confirm(GTK_WINDOW(self->window_),
                 absl::StrCat("選んだ ", count, " 語を消します。"), "消す")) {
      return;
    }
    GList* rows = gtk_tree_selection_get_selected_rows(selection, nullptr);
    // From the last row, since the following rows move.
    for (GList* row = g_list_last(rows); row != nullptr; row = row->prev) {
      const int entry_index =
          gtk_tree_path_get_indices(static_cast<GtkTreePath*>(row->data))[0];
      self->current()->mutable_entries()->DeleteSubrange(entry_index, 1);
    }
    g_list_free_full(rows, reinterpret_cast<GDestroyNotify>(gtk_tree_path_free));
    self->ShowIfError(self->dictionaries_.Save());
    self->ShowEntries();
  }

  static void OnNewDictionary(GtkButton* button, gpointer data) {
    DictionaryTool* self = Self(data);
    const std::string name = self->AskName("新しい辞書の名前", "");
    if (name.empty() ||
        self->ShowIfError(
            self->dictionaries_.storage().CreateDictionary(name).status())) {
      return;
    }
    self->ShowIfError(self->dictionaries_.Save());
    self->dictionaries_.ShowNames(
        self->combo_,
        static_cast<int>(self->dictionaries_.storage().dictionaries_size()) -
            1);
  }

  static void OnRenameDictionary(GtkButton* button, gpointer data) {
    DictionaryTool* self = Self(data);
    const std::string old_name = self->current()->name();
    const std::string name = self->AskName("辞書の名前", old_name);
    if (name.empty() || name == old_name ||
        self->ShowIfError(self->dictionaries_.storage().RenameDictionary(
            self->current()->id(), name))) {
      return;
    }
    self->ShowIfError(self->dictionaries_.Save());
    self->dictionaries_.ShowNames(self->combo_, self->index());
  }

  static void OnDeleteDictionary(GtkButton* button, gpointer data) {
    DictionaryTool* self = Self(data);
    UserDictionaryStorage& storage = self->dictionaries_.storage();
    if (!Confirm(GTK_WINDOW(self->window_),
                 absl::StrCat("辞書「", self->current()->name(), "」と、中の ",
                              self->current()->entries_size(),
                              " 語を消します。元に戻せません。"),
                 "消す") ||
        self->ShowIfError(storage.DeleteDictionary(self->current()->id()))) {
      return;
    }
    if (storage.dictionaries_size() == 0) {
      self->ShowIfError(
          storage.CreateDictionary(kDefaultDictionaryName).status());
    }
    self->ShowIfError(self->dictionaries_.Save());
    self->dictionaries_.ShowNames(self->combo_, 0);
  }

  static void OnImport(GtkButton* button, gpointer data) {
    DictionaryTool* self = Self(data);
    const std::string filename = self->AskFile(
        GTK_FILE_CHOOSER_ACTION_OPEN, "取り込むファイル", "取り込む");
    if (filename.empty()) {
      return;
    }
    std::string text;
    if (!ReadTextFile(filename.c_str(), &text)) {
      ShowMessage(GTK_WINDOW(self->window_), GTK_MESSAGE_ERROR,
                  "ファイルを読み込めませんでした。");
      return;
    }
    const int old_size = self->current()->entries_size();
    user_dictionary::StringTextLineIterator iterator(text);
    self->ShowIfError(user_dictionary::ImportFromTextLineIterator(
        user_dictionary::IME_AUTO_DETECT, &iterator, self->current()));
    self->ShowIfError(self->dictionaries_.Save());
    self->ShowEntries();
    ShowMessage(GTK_WINDOW(self->window_), GTK_MESSAGE_INFO,
                absl::StrCat(self->current()->entries_size() - old_size,
                             " 語を取り込みました。"));
  }

  static void OnExport(GtkButton* button, gpointer data) {
    DictionaryTool* self = Self(data);
    const std::string filename = self->AskFile(
        GTK_FILE_CHOOSER_ACTION_SAVE, "書き出すファイル", "書き出す");
    if (!filename.empty() &&
        !self->ShowIfError(self->dictionaries_.storage().ExportDictionary(
            self->current()->id(), filename))) {
      ShowMessage(GTK_WINDOW(self->window_), GTK_MESSAGE_INFO,
                  "書き出しました。");
    }
  }

  Dictionaries dictionaries_;
  GtkWidget* window_ = nullptr;
  GtkWidget* combo_ = nullptr;
  GtkWidget* view_ = nullptr;
  GtkWidget* status_ = nullptr;
  GtkListStore* store_ = nullptr;
};

}  // namespace

void RunDictionaryTool() { DictionaryTool().Run(); }

void RunWordRegisterDialog() {
  Dictionaries dictionaries;
  if (dictionaries.Open()) {
    RunEntryDialog(nullptr, &dictionaries, 0);
  }
}

}  // namespace mozc::gtk3
