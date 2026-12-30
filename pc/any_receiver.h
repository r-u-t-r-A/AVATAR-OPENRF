// SPDX-License-Identifier: GPL-2.0-only
// One receiver for the PC programs, whichever adapter is plugged in: the engine for the RTL8812EU, libt4u for the RTL8812BU. The same choice as in
// native/jni/jni.cpp for Android. The RTL8812BU has no binding, no VTX settings and no second adapter yet: these are refused with a reason.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>
#include <vector>
#include "engine.h"
#include "t4u.h"
namespace avrx {
// The USB IDs that are an RTL8812BU: the list of wifi-sdr's session.h (kPid8812bu, kUsbAliases). Keep it the same here, in kRule below and in appimage/avatar-openrx.
inline bool is_bu(const std::string &vid, const std::string &pid) { return (vid == "0bda" && pid == "b812") || (vid == "2357" && (pid == "0115" || pid == "0116" || pid == "012d" || pid == "0138")); }
// a81a = RTL8812EU, c812 = RTL8812CU, c82c = RTL8822CU, the rest RTL8812BU. uaccess: whoever sits at the computer, not everybody. One line for each vendor.
inline constexpr const char *kRules[] = {"SUBSYSTEM==\"usb\", ATTR{idVendor}==\"0bda\", ATTR{idProduct}==\"a81a|c812|c82c|b812\", TAG+=\"uaccess\"", "SUBSYSTEM==\"usb\", ATTR{idVendor}==\"2357\", ATTR{idProduct}==\"0115|0116|012d|0138\", TAG+=\"uaccess\""};
struct Adapters {
  int eu = 0, bu = 0, listeners = 0; bool eu_allowed = true, bu_allowed = true;   // plugged in; listeners: only good as a second adapter; allowed: we may open them
  bool use_bu() const { return !eu && bu; }                                        // the RTL8812EU can do more, so it goes first
  bool any() const { return eu || bu; }
  bool allowed() const { return use_bu() ? bu_allowed : eu_allowed; }
  const char *name() const { return use_bu() ? "RTL8812BU" : "RTL8812EU"; }
  static Adapters find() {
    Adapters r; std::error_code ec; auto rd = [](const std::filesystem::path &p) { std::ifstream f(p); std::string s; f >> s; return s; };
    for (const auto &e : std::filesystem::directory_iterator("/sys/bus/usb/devices", ec)) { const auto &p = e.path(); const std::string v = rd(p / "idVendor"), i = rd(p / "idProduct"); const bool eu = v == "0bda" && i == "a81a", bu = is_bu(v, i);
      if (v == "0bda" && (i == "c812" || i == "c82c")) r.listeners++; if (!eu && !bu) continue;
      char n[40]; std::snprintf(n, sizeof n, "/dev/bus/usb/%03d/%03d", std::atoi(rd(p / "busnum").c_str()), std::atoi(rd(p / "devnum").c_str())); (eu ? r.eu : r.bu)++; if (access(n, W_OK)) (eu ? r.eu_allowed : r.bu_allowed) = false; }
    return r; }
};
constexpr int kBuChannel = 5878;   // [M] the only channel tried with the RTL8812BU, see docs/RTL8812BU.md
class Receiver {
  Engine e_; EngineOut out_; bool bu_ = false; std::string refused_;
  static inline Receiver *self_ = nullptr;   // libt4u is plain C and has one receiver for the whole program
public:
  Receiver(EngineConfig c, EngineOut o) : e_(std::move(c), o), out_(std::move(o)) {}
  ~Receiver() { stop(); }
  Receiver(const Receiver &) = delete; Receiver &operator=(const Receiver &) = delete;
  bool start_radio(int fd, RadioTarget t, bool bu) {
    stop(); bu_ = bu; refused_.clear(); if (!bu) return e_.start_radio(fd, t);
    if (t.bind) refused_ = "binding does not work with the RTL8812BU yet. Use your goggles' ID instead"; else if (t.second) refused_ = "a second adapter does not work with the RTL8812BU yet"; if (!refused_.empty()) return false;
    self_ = this; return t4u_start(fd, t.channel_mhz, t.goggles, t.vtx, t.listen, {[](const uint8_t *d, size_t n, int key, int conf) { if (self_ && self_->out_.picture) self_->out_.picture(d, n, key, conf); }, [](const char *s) { if (self_ && self_->out_.log) self_->out_.log(s); }}); }
  bool start_replay(const std::string &p, bool loop) { stop(); bu_ = false; refused_.clear(); return e_.start_replay(p, loop); }
  void stop() { if (self_ == this) { t4u_stop(); self_ = nullptr; } e_.stop(); }
  bool bu() const { return bu_; }
  void power(int q) { t4u_power(q); e_.power(q); }   // RTL8812BU: in force from the next start
  void quality(bool m) { t4u_quality(m); e_.quality(m); }
  void ask(int every, int low, int base = 4) { if (!bu_) e_.ask(every, low, base); }
  bool command(const std::string &n) { return !bu_ && e_.command(n); }
  // 3 + 60 x 22: head and the largest OSD screen (osd.h).
  std::vector<uint16_t> osd(int known) { if (!bu_) return e_.osd(known); std::vector<uint16_t> s(3 + 60 * 22); s.resize(t4u_osd(known, s.data(), s.size())); return s; }
  std::string status() { if (!bu_) return e_.status(); if (!refused_.empty()) return "{\"state\":\"error\",\"error\":\"" + refused_ + "\"}"; char b[4096]; return t4u_status(b, sizeof b) ? std::string(b) : "{}"; }
};
} // namespace avrx
