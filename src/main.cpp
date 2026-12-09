#include <Arduino.h>
#include <LittleFS.h>

#include "AudioTools.h"
#include "AudioTools/AudioCodecs/CodecWAV.h"
#include "AudioTools/AudioLibs/I2SCodecStream.h"
#include "AudioBoard.h"

#include "buttons.h"
#include "codec_monitor.h"
#include "loop_store.h"
#include "looper.h"
#include "pads.h"
#include "pins.h"
#include "samples.h"
#include "ui.h"
#include "velocity.h"
#include "volume.h"

constexpr uint16_t LONG_PRESS_MS = 600;

// The guitar on LINE IN is always heard, mixed with the drums in the codec's
// analog path: no added latency, and the pot sets both. See codec_monitor.h.
constexpr LineInput MONITOR_INPUT  = LineInput::Line2;
// Input gain, 0..24 dB. A passive guitar into the codec's 20 kΩ line input
// peaked around -30 dBFS at +6 dB on the bench (2026-12-06): some 30 dB under a
// drum hit, and inaudible next to it. +18 dB brings those peaks to about -12.
// The OLED meter's clip lamp, and an "in: CLIP" log line, say if it's too much.
constexpr int       MONITOR_PGA_DB = 18;

// Bring-up aid: name every input event on serial. Pad hits are otherwise
// silent, which makes "the wiring is dead" and "there is simply no log line"
// impossible to tell apart. Logged here rather than in triggerPad() so
// retriggers coming out of the loop playhead don't spam the console.
constexpr bool LOG_INPUT = true;

// The codec always runs stereo. Sample files are mono to halve their size, so
// a converter sits in front of it and widens whatever the decoder produces —
// which also means an odd stereo file dropped in data/ just works, without
// reconfiguring I2S per hit.
AudioInfo info(44100, 2, 16);
I2SCodecStream out(AudioKitEs8388V1);

// Each hit's velocity scales its sample here. Attached as a plain Print, not
// as the codec's AudioStream, so a mono file's format change can't reach the
// codec and turn it mono: it keeps its fixed stereo setup.
VolumeStream        hit_gain(static_cast<Print&>(out));
LinearVolumeControl gain_is_amplitude;  // velocityGain() already gives the curve
ChannelFormatConverterStream conv(hit_gain);

WAVDecoder wav;
EncodedAudioStream decoder(&conv, &wav);
File audio_file;
StreamCopy copier(decoder, audio_file);

Looper    looper;
LoopStore store("/loop.dat");

// Also the LittleFS directory names: /kick, /snare, /hat.
const char* const PAD_NAMES[pads::COUNT] = {"kick", "snare", "hat"};

Button fs_primary;
Button fs_stop;

uint8_t pad_hits_frame       = 0;
uint8_t pad_velocity_frame[pads::COUNT] = {FULL_VELOCITY, FULL_VELOCITY, FULL_VELOCITY};
bool    sample_changed_frame = false;
int     last_pad             = 0;  // which bank a pad-hold cycles

// Handed to the UI core, which keeps every blocking peripheral call off the
// audio core.
void setCodecVolume(float v) { out.setVolume(v); }

// Routes LINE IN into the output mixers. Each register is read back, since a
// write the codec didn't take would otherwise just sound like a dead input.
void startGuitarMonitor() {
  CodecWrite writes[MONITOR_WRITES];
  int n = monitorWrites(MONITOR_INPUT, MONITOR_PGA_DB, writes, MONITOR_WRITES);
  for (int i = 0; i < n; ++i) {
    uint8_t back = 0;
    if (es8388_write_reg(writes[i].reg, writes[i].value) != 0 ||
        es8388_read_reg(writes[i].reg, &back) != 0 || back != writes[i].value) {
      Serial.printf("pedal: guitar monitor FAILED at codec reg 0x%02X (wrote 0x%02X, read 0x%02X)\n",
                    writes[i].reg, writes[i].value, back);
      return;
    }
  }
  Serial.printf("pedal: guitar monitor on, LINE IN via %s, input gain +%d dB\n",
                MONITOR_INPUT == LineInput::Line1 ? "LIN1" : "LIN2", MONITOR_PGA_DB / 3 * 3);
}

void play(int pad, uint8_t velocity) {
  if (audio_file) audio_file.close();
  audio_file = samples::open(pad);
  if (!audio_file) {
    Serial.printf("pedal: no sample for %s\n", PAD_NAMES[pad]);
    return;
  }
  hit_gain.setVolume(velocityGain(velocity));
  decoder.begin();
  copier.begin(decoder, audio_file);
}

void triggerPad(int pad, uint8_t velocity, bool log_to_loop, uint32_t now) {
  pad_hits_frame |= (1 << pad);
  pad_velocity_frame[pad] = velocity;
  last_pad = pad;
  play(pad, velocity);
  if (log_to_loop) looper.onDrumHit((uint8_t)pad, now, velocity);
}

void logState() {
  if (LOG_INPUT) Serial.printf("looper: %s\n", looper.stateName());
}

void handleFootswitches(uint32_t now) {
  switch (fs_primary.poll(now)) {
    case PressEvent::Short:
      if (LOG_INPUT) Serial.println("fs1 tap");
      looper.onPrimaryPress(now);
      logState();
      break;
    case PressEvent::Long: {
      if (LOG_INPUT) Serial.println("fs1 hold");
      int dropped = looper.onUndo();
      if (dropped < 0) Serial.println("looper: nothing to undo");
      else Serial.printf("looper: undo dropped %d event(s), %u layer(s) left\n", dropped,
                         (unsigned)looper.layerCount());
      break;
    }
    case PressEvent::None: break;
  }

  switch (fs_stop.poll(now)) {
    case PressEvent::Short:
      if (LOG_INPUT) Serial.println("fs2 tap");
      looper.onPlayStopPress(now);
      logState();
      break;
    case PressEvent::Long:
      if (LOG_INPUT) Serial.println("fs2 hold");
      looper.onClearPress();
      logState();
      break;
    case PressEvent::None: break;
  }
}

// A hit's loudness is its velocity times the pot's volume, so both are logged:
// what the pad sensed, and what the knob reads and the codec was given.
void logPadHit(int pad, uint8_t velocity) {
  ui::PotReading p = ui::pot();
  Serial.printf("pad%d %-5s  vel %3d (%+5.1f dB)  vol %3d%% = %+5.1f dB  (pot raw %4d/4095)\n",
                pad + 1, PAD_NAMES[pad], velocity, 20.0f * log10f(velocityGain(velocity)),
                (int)(p.volume * 100.0f + 0.5f), codecVolumeDb(p.volume), p.counts);
}

void handlePads(uint32_t now) {
  PressEvent events[pads::COUNT];
  uint8_t    velocity[pads::COUNT];
  pads::poll(now, events, velocity);
  for (int i = 0; i < pads::COUNT; ++i) {
    switch (events[i]) {
      case PressEvent::Short:
        if (LOG_INPUT) logPadHit(i, velocity[i]);
        triggerPad(i, velocity[i], /*log_to_loop=*/true, now);
        break;
      case PressEvent::Long:
        if (LOG_INPUT) Serial.printf("pad%d hold\n", i + 1);
        // Hold a pad to audition the next sample in its bank. Costs no pin,
        // and puts the control on the thing it configures.
        if (samples::cycle(i)) {
          last_pad             = i;
          sample_changed_frame = true;
          play(i, FULL_VELOCITY);
        }
        break;
      case PressEvent::None:
        break;
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(50);
  Serial.println("pedal: booting");

  if (!LittleFS.begin()) {
    // Most likely cause is a partition-table change moving the filesystem
    // offset, which orphans whatever was flashed at the old one.
    Serial.println("pedal: LittleFS mount FAILED — run: pio run -t uploadfs");
    while (true) delay(1000);
  }

  samples::begin(PAD_NAMES, pads::COUNT);

  // Full duplex: the ADC side feeds the OLED's input meter. The guitar reaches
  // the output through the codec's analog mixer, not through these samples.
  auto cfg = out.defaultConfig(RXTX_MODE);
  cfg.copyFrom(info);
  cfg.input_device = MONITOR_INPUT == LineInput::Line1 ? ADC_INPUT_LINE1 : ADC_INPUT_LINE2;
  // The driver would otherwise start the board's SD card over SPI on GPIO
  // 13/14/15 — the pot, FS2 and the spare. There is no card.
  cfg.sd_active = false;
  if (!out.begin(cfg)) {
    Serial.println("pedal: codec init FAILED");
    while (true) delay(1000);
  }
  startGuitarMonitor();

  // Mono in, stereo out. The decoder re-notifies this on every file, so the
  // "from" side follows whatever is actually playing.
  conv.begin(AudioInfo(44100, 1, 16), info.channels);
  hit_gain.begin(info);
  hit_gain.setVolumeControl(gain_is_amplitude);  // after begin(), which sets its own

  // Everything below claims pins after the codec: out.begin() sets GPIO 21 as
  // its amp enable, and also sets the board's key pins (5, 18, 19, 23) and LED
  // pin (22) to its own defaults, which we then take back.
  if (!pads::begin(PressMode::InstantLong, LONG_PRESS_MS)) {
    Serial.println("pedal: pads did not come up (footswitches still work)");
  }
  Serial.printf("pedal: pads from %s\n", pads::source());

  // Two footswitches have to carry five functions, so the primary fires on the
  // press edge (a punch-in must land under the foot) and still reports a hold.
  fs_primary.begin(PIN_FS_PRIMARY, true, PressMode::InstantLong, LONG_PRESS_MS);
  fs_stop.begin(PIN_FS_STOP, true, PressMode::ShortLong, LONG_PRESS_MS);
  if (digitalRead(PIN_FS_PRIMARY) == LOW) {
    // The board pulls IO21 down (R51, on the speaker-amp enable), which beats
    // the internal pull-up. Without the 1 kΩ pull-up FS1 reads pressed at rest.
    // It's ignored until it reads released, so this can't start a recording.
    Serial.println("pedal: FS1 (IO21) reads pressed at boot, ignored until released. Fit its 1 kΩ pull-up");
  }

  store.load(looper);  // comes back Stopped, or stays Empty

  if (!ui::begin(setCodecVolume)) {
    Serial.println("pedal: OLED init FAILED (continuing headless)");
  }

  Serial.println("pedal: ready");
}

void loop() {
  uint32_t now = millis();

  // Footswitches first, so a pad struck together with the punch-in lands on
  // the loop's downbeat instead of just before the recording starts.
  handleFootswitches(now);
  handlePads(now);

  // Pull events whose timestamps came due this tick and retrigger drums.
  DrumEvent ev_buf[16];
  int n = looper.tick(now, ev_buf, 16);
  for (int i = 0; i < n; ++i) {
    uint8_t pad = ev_buf[i].pad;
    if (pad < pads::COUNT) triggerPad(pad, ev_buf[i].velocity, /*log_to_loop=*/false, now);
  }

  copier.copy();

  // Flush outside the state transition that dirtied it. A typical loop is a
  // few hundred bytes, so the write is short; a maxed-out 1024-event log is
  // 8 KB and will cost one audible hiccup.
  if (looper.takeDirty()) store.save(looper);

  UiSnapshot snap;
  snap.state          = looper.state();
  snap.length_ms      = looper.lengthMs();
  snap.position_ms    = looper.positionMs();
  snap.layers         = looper.layerCount();
  snap.muted          = looper.isMuted();
  snap.pad_hits       = pad_hits_frame;
  for (int i = 0; i < pads::COUNT; ++i) snap.pad_velocity[i] = pad_velocity_frame[i];
  snap.sample_name    = samples::name(last_pad);
  snap.sample_index   = (uint8_t)samples::index(last_pad);
  snap.sample_count   = (uint8_t)samples::count(last_pad);
  snap.sample_changed = sample_changed_frame;
  ui::publish(snap);

  pad_hits_frame       = 0;
  sample_changed_frame = false;
}
