/*
 * Copyright 2015 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <string>
#include <sysexits.h>

#include <base/bind.h>
#include <base/command_line.h>
#include <base/macros.h>
#include <chromeos/daemons/dbus_daemon.h>
#include <chromeos/syslog_logging.h>

#include "animation.h"
#include "buffet/dbus-proxies.h"
#include "ledservice/dbus-proxies.h"

using com::android::Weave::CommandProxy;
using com::android::Weave::ManagerProxy;
using com::android::LEDService::ServiceProxy;

namespace {
// Helper function to get a command parameter of particular type T from the
// command parameter list. Returns default value for type T (e.g. 0 for int or
// or "" for std::string) if the parameter with the given name is not found or
// is of incorrect type.
template <typename T>
T GetParameter(const chromeos::VariantDictionary& parameters,
               const std::string& name) {
  T value{};
  auto p = parameters.find(name);
  if (p != parameters.end())
    p->second.GetValue<T>(&value);
  return value;
}
}  // anonymous namespace

class Daemon final : public chromeos::DBusDaemon {
 public:
  Daemon() = default;

 protected:
  int OnInit() override;

 private:
  void OnLEDServiceConnected(ServiceProxy* service);
  void OnLEDServiceDisconnected(const dbus::ObjectPath& object_path);

  // Main callback invoked when new command is added to Buffet's command queue.
  void OnCommand(CommandProxy* command);

  // Particular command handlers for various commands.
  void OnSet(CommandProxy* command);
  void OnToggle(CommandProxy* command);
  void OnAnimate(CommandProxy* command);

  // Helper methods to propagate device state changes to Buffet and hence to
  // the cloud server or local clients.
  void NotifyDeviceStateChanged();
  void UpdateDeviceState(ManagerProxy* manager);

  // Weaved's D-Bus object manager class that is used to communicate with Weaved
  // and receive Weave commands from local clients or GCD server.
  std::unique_ptr<com::android::Weave::ObjectManagerProxy> weaved_object_mgr_;

  // LEDService's D-Bus object manager.
  std::unique_ptr<com::android::LEDService::ObjectManagerProxy> led_object_mgr_;

  // Device state variables.
  std::string status_{"idle"};

  // LED service interface.
  ServiceProxy* led_service_{nullptr};

  // Current animation;
  std::unique_ptr<Animation> animation_;

  DISALLOW_COPY_AND_ASSIGN(Daemon);
};

int Daemon::OnInit() {
  int return_code = chromeos::DBusDaemon::OnInit();
  if (return_code != EX_OK)
    return return_code;

  weaved_object_mgr_.reset(new com::android::Weave::ObjectManagerProxy{bus_});
  weaved_object_mgr_->SetCommandAddedCallback(
      base::Bind(&Daemon::OnCommand, base::Unretained(this)));
  weaved_object_mgr_->SetManagerAddedCallback(
      base::Bind(&Daemon::UpdateDeviceState, base::Unretained(this)));

  led_object_mgr_.reset(new com::android::LEDService::ObjectManagerProxy{bus_});
  led_object_mgr_->SetServiceAddedCallback(
      base::Bind(&Daemon::OnLEDServiceConnected, base::Unretained(this)));
  led_object_mgr_->SetServiceRemovedCallback(
      base::Bind(&Daemon::OnLEDServiceDisconnected, base::Unretained(this)));

  LOG(INFO) << "Waiting for commands...";
  return EX_OK;
}

void Daemon::OnLEDServiceConnected(ServiceProxy* service) {
  led_service_ = service;
  NotifyDeviceStateChanged();
}

void Daemon::OnLEDServiceDisconnected(const dbus::ObjectPath& object_path) {
  animation_.reset();
  led_service_ = nullptr;
}

void Daemon::OnCommand(CommandProxy* command) {
  if (command->state() != "queued")
    return;

  LOG(INFO) << "Command: " << command->name();
  if (command->name() == "_ledflasher._set") {
    OnSet(command);
  } else if (command->name() == "_ledflasher._toggle") {
    OnToggle(command);
  } else if (command->name() == "_ledflasher._animate") {
    OnAnimate(command);
  }
}

void Daemon::OnSet(CommandProxy* command) {
  int index = GetParameter<int>(command->parameters(), "_led");
  CHECK(index > 0);
  bool on = GetParameter<bool>(command->parameters(), "_on");
  if (!led_service_) {
    CHECK(command->Abort("system_error", "ledservice unavailable", nullptr));
    return;
  }
  chromeos::ErrorPtr error;
  if (!led_service_->SetLED(index - 1, on, &error)) {
    CHECK(command->Abort(error->GetCode(), error->GetMessage(), nullptr));
    return;
  }
  animation_.reset();
  status_ = "idle";
  NotifyDeviceStateChanged();
  CHECK(command->Complete({}, nullptr));
}

void Daemon::OnToggle(CommandProxy* command) {
  int index = GetParameter<int>(command->parameters(), "_led");
  CHECK(index > 0);
  index--;
  bool on = false;
  if (!led_service_) {
    CHECK(command->Abort("system_error", "ledservice unavailable", nullptr));
    return;
  }
  chromeos::ErrorPtr error;
  if(!led_service_->GetLED(index, &on, &error) ||
     !led_service_->SetLED(index, !on, &error)) {
    CHECK(command->Abort(error->GetCode(), error->GetMessage(), nullptr));
    return;
  }
  animation_.reset();
  status_ = "idle";
  NotifyDeviceStateChanged();
  CHECK(command->Complete({}, nullptr));
}

void Daemon::OnAnimate(CommandProxy* command) {
  if (!led_service_)
    return;

  double duration = GetParameter<double>(command->parameters(), "_duration");
  std::string type = GetParameter<std::string>(command->parameters(), "_type");
  animation_ = Animation::Create(led_service_, type,
                                 base::TimeDelta::FromSecondsD(duration));
  if (animation_) {
    status_ = "animating";
    animation_->Start();
  } else {
    status_ = "idle";
  }
  NotifyDeviceStateChanged();
  CHECK(command->Complete({}, nullptr));
}

void Daemon::UpdateDeviceState(ManagerProxy* manager) {
  if (!led_service_)
    return;

  std::vector<bool> leds;
  if (!led_service_->GetAllLEDs(&leds, nullptr))
    return;

  chromeos::VariantDictionary state_change{
    {"_ledflasher._status", status_},
    {"_ledflasher._leds", leds},
  };
  CHECK(manager->UpdateState(state_change, nullptr));
}

void Daemon::NotifyDeviceStateChanged() {
  ManagerProxy* manager = weaved_object_mgr_->GetManagerProxy();
  if (manager)
    UpdateDeviceState(manager);
}

int main(int argc, char* argv[]) {
  base::CommandLine::Init(argc, argv);
  chromeos::InitLog(chromeos::kLogToSyslog |
                    chromeos::kLogHeader);
  Daemon daemon;
  return daemon.Run();
}
