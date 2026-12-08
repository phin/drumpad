#include "velocity_pads.h"

#include "ads1115.h"
#include "velocity.h"

void VelocityPads::begin(I2cBus& bus, uint8_t addr, const uint8_t channels[PADS],
                         uint32_t long_press_us) {
  *this = VelocityPads();
  bus_  = &bus;
  addr_ = addr;
  for (int i = 0; i < PADS; ++i) {
    channels_[i] = channels[i];
    strikes_[i].configure(long_press_us);
  }
}

void VelocityPads::succeeded() {
  failures_ = 0;
  if (!connected_) changed_ = true;
  connected_ = true;
}

void VelocityPads::failed() {
  if (failures_ >= GRACE_READS || ++failures_ < GRACE_READS) return;
  if (connected_) changed_ = true;
  connected_ = false;
  for (StrikeDetector& s : strikes_) s.release();
}

void VelocityPads::poll(uint32_t now_us, PressEvent out[PADS], uint8_t velocity[PADS]) {
  for (int i = 0; i < PADS; ++i) {
    out[i]      = PressEvent::None;
    velocity[i] = FULL_VELOCITY;
  }
  if (!bus_) return;

  if (converting_) {
    if (now_us - started_us_ < ads::READY_US) return;
    converting_ = false;
    int16_t counts;
    if (ads::readConversion(*bus_, addr_, counts)) {
      succeeded();
      counts_[current_] = counts;
      out[current_]     = strikes_[current_].update(counts, now_us, velocity[current_]);
      current_          = (current_ + 1) % PADS;
    } else {
      failed();
    }
  }

  // Stamped with this call's time, before the read above, so READY_US covers
  // the transfers too.
  if (ads::startConversion(*bus_, addr_, channels_[current_])) {
    converting_ = true;
    started_us_ = now_us;
  } else {
    failed();
  }
}

bool VelocityPads::takeConnectionChange(bool& now_connected) {
  if (!changed_) return false;
  changed_      = false;
  now_connected = connected_;
  return true;
}
