/* Copyright (C) 2025 OnionHEN / LightningMods */

#include "daemon_power_state.hpp"
#include <onion/platform.h>
#include <ps5/kernel.h>
#include <cstdint>
#include <mutex>

extern "C" {
int sceKernelOpenEventFlag(intptr_t *event_flag, const char *name);
int sceKernelPollEventFlag(intptr_t event_flag, uint64_t bits,
                           unsigned int wait_mode, uint64_t *result);
int sceKernelCloseEventFlag(intptr_t event_flag);
}

namespace {

/* kernel_get_fw_version() returns 0xAABB0000; normalize to 0xAABB. */
constexpr uint32_t kMinSupportedFirmware = 0x0100;
constexpr uint32_t kMaxSupportedFirmware = 0x1360;

struct SuspendStateSyntax {
  unsigned int state_mask;
  unsigned int wait_mode_or;
  unsigned int suspend_on_going;
  unsigned int main_on_standby;
  unsigned int working;
};

/* The supported firmware range uses SceSystemStateMgrInfo's low-16-bit
 * state codes and the kernel event-flag OR poll API. Keep the profile selected
 * at runtime so any future firmware-specific ABI change has an explicit entry. */
constexpr SuspendStateSyntax kSystemStateSyntaxV1{
    0xffff, 2, 300, 500, 1000};

uint32_t normalized_firmware_version(uint32_t raw) {
  return raw > 0xffffu ? raw >> 16 : raw;
}

const SuspendStateSyntax *suspend_state_syntax_for_firmware(uint32_t raw) {
  const uint32_t version = normalized_firmware_version(raw);
  if (version < kMinSupportedFirmware || version > kMaxSupportedFirmware)
    return nullptr;
  return &kSystemStateSyntaxV1;
}

std::mutex g_power_state_mutex;
intptr_t g_state_event_flag = -1;
int g_last_open_error = 0;
DaemonPowerState g_last_reported_state = DaemonPowerState::Unknown;
unsigned int g_last_reported_code = 0;
uint32_t g_firmware_raw = 0;
uint32_t g_last_reported_firmware = UINT32_MAX;
const SuspendStateSyntax *g_suspend_syntax = nullptr;
bool g_firmware_detected = false;
bool g_in_standby_cycle = false;

const SuspendStateSyntax *detect_suspend_syntax_locked() {
  if (!g_firmware_detected) {
    g_firmware_raw = kernel_get_fw_version();
    g_suspend_syntax = suspend_state_syntax_for_firmware(g_firmware_raw);
    g_firmware_detected = true;
    if (g_suspend_syntax) {
      LOG_INFO("rest: detected firmware 0x%04x; using SceSystemStateMgrInfo syntax v1",
               normalized_firmware_version(g_firmware_raw));
    } else {
      LOG_WARN("rest: firmware 0x%08x has no verified suspend-state syntax; state tracking disabled",
               g_firmware_raw);
    }
  }
  return g_suspend_syntax;
}

const char *state_name(DaemonPowerState state) {
  switch (state) {
  case DaemonPowerState::Working:
    return "WORKING";
  case DaemonPowerState::MainOnStandby:
    return "MAIN_ON_STANDBY";
  case DaemonPowerState::SuspendOnGoing:
    return "SUSPEND_ON_GOING";
  case DaemonPowerState::Unknown:
    return "UNKNOWN";
  }
  return "UNKNOWN";
}

bool ensure_event_flag_locked() {
  if (g_state_event_flag >= 0) {
    return true;
  }

  const int rc = sceKernelOpenEventFlag(&g_state_event_flag,
                                        "SceSystemStateMgrInfo");
  if (rc < 0) {
    g_state_event_flag = -1;
    if (rc != g_last_open_error) {
      LOG_DEBUG("rest: power state event flag unavailable rc=0x%x", rc);
      g_last_open_error = rc;
    }
    return false;
  }
  g_last_open_error = 0;
  LOG_DEBUG("rest: power state event flag opened handle=%lld",
            static_cast<long long>(g_state_event_flag));
  return true;
}

DaemonPowerState read_state_locked(uint64_t *raw_pattern_out,
                                   unsigned int *code_out) {
  if (raw_pattern_out)
    *raw_pattern_out = 0;
  if (code_out)
    *code_out = 0;

  const SuspendStateSyntax *syntax = detect_suspend_syntax_locked();
  if (!syntax)
    return DaemonPowerState::Unknown;

  if (!ensure_event_flag_locked()) {
    return DaemonPowerState::Unknown;
  }

  uint64_t pattern = 0;
  const int rc = sceKernelPollEventFlag(g_state_event_flag, UINT64_MAX,
                                        syntax->wait_mode_or, &pattern);
  if (rc < 0) {
    LOG_DEBUG("rest: power state event flag poll failed rc=0x%x", rc);
    (void)sceKernelCloseEventFlag(g_state_event_flag);
    g_state_event_flag = -1;
    return DaemonPowerState::Unknown;
  }

  const unsigned int code =
      static_cast<unsigned int>(pattern & syntax->state_mask);
  if (raw_pattern_out)
    *raw_pattern_out = pattern;
  if (code_out)
    *code_out = code;

  switch (code) {
  case kSystemStateSyntaxV1.working:
    return DaemonPowerState::Working;
  case kSystemStateSyntaxV1.main_on_standby:
    return DaemonPowerState::MainOnStandby;
  case kSystemStateSyntaxV1.suspend_on_going:
    return DaemonPowerState::SuspendOnGoing;
  default:
    return DaemonPowerState::Unknown;
  }
}

void update_standby_cycle_locked(DaemonPowerState state) noexcept {
  if (state == DaemonPowerState::SuspendOnGoing ||
      state == DaemonPowerState::MainOnStandby) {
    g_in_standby_cycle = true;
  } else if (state == DaemonPowerState::Working) {
    g_in_standby_cycle = false;
  }
}

} // namespace

DaemonPowerState daemon_power_state_get() {
  std::lock_guard<std::mutex> lock(g_power_state_mutex);
  uint64_t raw_pattern = 0;
  unsigned int code = 0;
  const DaemonPowerState state = read_state_locked(&raw_pattern, &code);
  update_standby_cycle_locked(state);
  if (state != g_last_reported_state ||
      (state == DaemonPowerState::Unknown && code != g_last_reported_code) ||
      g_firmware_raw != g_last_reported_firmware) {
    LOG_INFO("rest: power state -> %s (fw=0x%04x code=%u raw=0x%llx standby_cycle=%d)",
             state_name(state), normalized_firmware_version(g_firmware_raw),
             code, static_cast<unsigned long long>(raw_pattern),
             g_in_standby_cycle ? 1 : 0);
    g_last_reported_state = state;
    g_last_reported_code = code;
    g_last_reported_firmware = g_firmware_raw;
  }
  return state;
}

bool daemon_power_state_is_sleeping(DaemonPowerState state) {
  return state == DaemonPowerState::MainOnStandby ||
         state == DaemonPowerState::SuspendOnGoing;
}

bool daemon_power_state_is_sleeping() {
  return daemon_power_state_is_sleeping(daemon_power_state_get());
}

bool daemon_power_state_in_standby_cycle() {
  std::lock_guard<std::mutex> lock(g_power_state_mutex);
  uint64_t raw_pattern = 0;
  unsigned int code = 0;
  const DaemonPowerState state = read_state_locked(&raw_pattern, &code);
  update_standby_cycle_locked(state);
  return g_in_standby_cycle;
}
