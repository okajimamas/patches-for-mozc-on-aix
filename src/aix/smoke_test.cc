// Copyright 2026 okajimamas
// SPDX-License-Identifier: BSD-3-Clause

// Converts several readings in-process and prints the candidates.
//
// The output must be the same on all hosts, so comparing it with the output on
// x86-64 Linux verifies that the little endian data set is read correctly.

#include <sys/stat.h>
#include <unistd.h>

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

#include "absl/status/statusor.h"
#include "absl/strings/string_view.h"
#include "base/system_util.h"
#include "client/user_dictionary/user_dictionary_storage.h"
#include "data_manager/oss/oss_data_manager.h"
#include "engine/engine.h"
#include "protocol/commands.pb.h"
#include "protocol/user_dictionary_storage.pb.h"
#include "session/session_handler.h"

namespace mozc {
namespace {

using ::mozc::commands::Command;
using ::mozc::commands::Input;
using ::mozc::commands::KeyEvent;
using ::mozc::commands::Output;

class Driver {
 public:
  explicit Driver(std::unique_ptr<Engine> engine)
      : handler_(std::move(engine)) {
    Command command;
    command.mutable_input()->set_type(Input::CREATE_SESSION);
    handler_.EvalCommand(&command);
    id_ = command.output().id();
  }

  Output SendSpecialKey(KeyEvent::SpecialKey key) {
    KeyEvent event;
    event.set_special_key(key);
    return Send(event);
  }

  Output Type(absl::string_view text) {
    Output output;
    for (const char c : text) {
      KeyEvent event;
      event.set_key_code(static_cast<uint8_t>(c));
      output = Send(event);
    }
    return output;
  }

 private:
  Output Send(const KeyEvent& event) {
    Command command;
    command.mutable_input()->set_type(Input::SEND_KEY);
    command.mutable_input()->set_id(id_);
    *command.mutable_input()->mutable_key() = event;
    handler_.EvalCommand(&command);
    return command.output();
  }

  SessionHandler handler_;
  uint64_t id_ = 0;
};

std::string Preedit(const Output& output) {
  std::string result;
  for (const auto& segment : output.preedit().segment()) {
    if (!result.empty()) {
      result += "|";
    }
    result += segment.value();
  }
  return result;
}

// The server indexes these words at runtime, unlike the system dictionary. So
// this checks that the index does not depend on the byte order.
bool CreateUserDictionary() {
  UserDictionaryStorage storage;
  const absl::StatusOr<uint64_t> id = storage.CreateDictionary("test");
  if (!id.ok() || !storage.Lock()) {
    return false;
  }
  user_dictionary::UserDictionary* dictionary = storage.GetUserDictionary(*id);
  const auto add = [&](absl::string_view key, absl::string_view value,
                       user_dictionary::UserDictionary::PosType pos) {
    user_dictionary::UserDictionary::Entry* entry = dictionary->add_entries();
    entry->set_key(key);
    entry->set_value(value);
    entry->set_pos(pos);
  };
  add("あいっくすもずく", "AIX版Mozc",
      user_dictionary::UserDictionary::NOUN);
  add("もずる", "藻擦る", user_dictionary::UserDictionary::RA_GROUP1_VERB);
  return storage.Save().ok();
}

int Run() {
  const char* tmpdir = ::getenv("TMPDIR");
  std::string dir = std::string(tmpdir != nullptr ? tmpdir : "/tmp") +
                    "/mozc_smoke_XXXXXX";
  if (::mkdtemp(dir.data()) == nullptr) {
    std::cerr << "mkdtemp failed" << std::endl;
    return 1;
  }
  SystemUtil::SetUserProfileDirectory(dir);
  if (!CreateUserDictionary()) {
    std::cerr << "Cannot create a user dictionary" << std::endl;
    return 1;
  }

  auto engine = Engine::CreateEngine(std::make_unique<oss::OssDataManager>());
  if (!engine.ok()) {
    std::cerr << engine.status() << std::endl;
    return 1;
  }
  Driver driver(*std::move(engine));
  driver.SendSpecialKey(KeyEvent::ON);

  constexpr absl::string_view kInputs[] = {
      "nihongo", "watashinonamaehanakanodesu", "kyouhaiitenkidesune",
      "konnichiha", "toukyoutominatoku", "kishanokishagakishadekishasita",
      "arigatougozaimasu", "123", "ika", "neko", "kaigihajuujikarahajimarimasu",
      "sinnkansenniniotteoosakanihe", "kao", "shikaku", "ohayou", "a", "aruku",
      "1000000", "yajirusi", "google", "aikkusumozuku", "mozutta",
  };
  bool ok = true;
  for (const absl::string_view input : kInputs) {
    const Output typed = driver.Type(input);
    std::cout << input << "\t" << Preedit(typed) << "\t";
    for (const auto& c : typed.candidate_window().candidate()) {
      std::cout << "<" << c.value() << ">";
    }
    driver.SendSpecialKey(KeyEvent::SPACE);
    const Output converted = driver.SendSpecialKey(KeyEvent::SPACE);
    std::cout << "\t" << Preedit(converted) << "\t";
    for (const auto& c : converted.all_candidate_words().candidates()) {
      std::cout << "[" << c.value() << "]";
    }
    std::cout << std::endl;
    ok &= converted.has_preedit();
    driver.SendSpecialKey(KeyEvent::ENTER);
  }
  return ok ? 0 : 1;
}

}  // namespace
}  // namespace mozc

int main() { return mozc::Run(); }
