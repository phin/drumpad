#include <Arduino.h>
#include <LittleFS.h>

#include "AudioTools.h"
#include "AudioTools/AudioCodecs/CodecWAV.h"
#include "AudioTools/AudioLibs/I2SCodecStream.h"
#include "AudioBoard.h"

#include "buttons.h"
#include "looper.h"
#include "pins.h"
#include "samples.h"
#include "ui.h"

constexpr uint16_t LONG_PRESS_MS = 600;
constexpr char     LOOP_FILE[]   = "/loop.dat";

// Bring-up aid: name every input event on serial. Pad hits are otherwise
// silent, which makes "the wiring is dead" and "there is simply no log line"
// impossible to tell apart. Logged from loop() rather than triggerPad() so
// retriggers coming out of the loop playhead don't spam the console.
constexpr bool LOG_INPUT = true;

// The codec always runs stereo. Sample files are mono to halve their size, so
// a converter sits in front of it and widens whatever the decoder produces —
// which also means an odd stereo file dropped in data/ just works, without
// reconfiguring I2S per hit.
AudioInfo info(44100, 2, 16);
I2SCodecStream out(AudioKitEs8388V1);
ChannelFormatConverterStream conv(out);

WAVDecoder wav;
EncodedAudioStream decoder(&conv, &wav);
File audio_file;
StreamCopy copier(decoder, audio_file);

Looper looper;

constexpr int PAD_COUNT = 3;

// Also the LittleFS directory names: /kick, /snare, /hat.
const char* const PAD_NAMES[PAD_COUNT] = {"kick", "snare", "hat"};
const int         PAD_PINS[PAD_COUNT]  = {PIN_PAD1, PIN_PAD2, PIN_PAD3};

Button pad_btns[PAD_COUNT];
Button fs_primary;
Button fs_stop;

uint8_t pad_hits_frame       = 0;
bool    sample_changed_frame = false;
int     last_pad             = 0;  // which bank a pad-hold cycles

// Handed to the UI core, which keeps every blocking peripheral call off the
// audio core.
void setCodecVolume(float v) { out.setVolume(v); }

void play(int pad) {
  if (audio_file) audio_file.close();
  audio_file = samples::open(pad);
  if (!audio_file) {
    Serial.printf("pedal: no sample for %s\n", PAD_NAMES[pad]);
    return;
  }
  decoder.begin();
  copier.begin(decoder, audio_file);
}

void triggerPad(int pad, bool log_to_loop) {
  pad_hits_frame |= (1 << pad);
  last_pad = pad;
  play(pad);
  if (log_to_loop) looper.onDrumHit((uint8_t)pad);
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

  samples::begin(PAD_NAMES, PAD_COUNT);

  auto cfg = out.defaultConfig(TX_MODE);
  cfg.copyFrom(info);
  if (!out.begin(cfg)) {
    Serial.println("pedal: codec init FAILED");
    while (true) delay(1000);
  }

  // Mono in, stereo out. The decoder re-notifies this on every file, so the
  // "from" side follows whatever is actually playing.
  conv.begin(AudioInfo(44100, 1, 16), info.channels);

  // Inputs are claimed here, after the codec: GPIO 21 is its PA enable and
  // out.begin() takes it as OUTPUT HIGH. Reclaiming it as an input leaves the
  // unused speaker amps statically enabled; pressing FS1 briefly mutes them.
  for (int i = 0; i < PAD_COUNT; ++i) {
    // Hits fire on the press edge; holding is a separate gesture that cycles
    // the pad's sample bank.
    pad_btns[i].begin(PAD_PINS[i], /*use_internal_pullup=*/true,
                      PressMode::InstantLong, LONG_PRESS_MS);
  }
  // Two footswitches have to carry five functions, so the primary fires on the
  // press edge (a punch-in must land under the foot) and still reports a hold.
  fs_primary.begin(PIN_FS_PRIMARY, true, PressMode::InstantLong, LONG_PRESS_MS);
  fs_stop.begin(PIN_FS_STOP, true, PressMode::ShortLong, LONG_PRESS_MS);

  if (!looper.begin(30, 44100, 1)) {
    Serial.println("pedal: looper begin FAILED (continuing without loop)");
  }
  looper.loadFrom(LOOP_FILE);  // comes back Stopped, or stays Empty

  if (!ui::begin(setCodecVolume)) {
    Serial.println("pedal: OLED init FAILED (continuing headless)");
  }

  Serial.println("pedal: ready");
}

void loop() {
  uint32_t now = millis();

  for (int i = 0; i < PAD_COUNT; ++i) {
    switch (pad_btns[i].poll(now)) {
      case PressEvent::Short:
        if (LOG_INPUT) Serial.printf("pad%d %s\n", i + 1, PAD_NAMES[i]);
        triggerPad(i, /*log_to_loop=*/true);
        break;
      case PressEvent::Long:
        if (LOG_INPUT) Serial.printf("pad%d hold\n", i + 1);
        // Hold a pad to audition the next sample in its bank. Costs no pin,
        // and puts the control on the thing it configures.
        if (samples::cycle(i)) {
          last_pad             = i;
          sample_changed_frame = true;
          play(i);
        }
        break;
      case PressEvent::None:
        break;
    }
  }

  switch (fs_primary.poll(now)) {
    case PressEvent::Short:
      if (LOG_INPUT) Serial.println("fs1 tap");
      looper.onPrimaryPress();
      break;
    case PressEvent::Long:
      if (LOG_INPUT) Serial.println("fs1 hold");
      looper.onUndo();
      break;
    case PressEvent::None: break;
  }

  switch (fs_stop.poll(now)) {
    case PressEvent::Short:
      if (LOG_INPUT) Serial.println("fs2 tap");
      looper.onPlayStopPress();
      break;
    case PressEvent::Long:
      if (LOG_INPUT) Serial.println("fs2 hold");
      looper.onClearPress();
      break;
    case PressEvent::None: break;
  }

  // Pull events whose timestamps came due this tick and retrigger drums.
  DrumEvent ev_buf[16];
  int n = looper.tick(now, ev_buf, 16);
  for (int i = 0; i < n; ++i) {
    uint8_t pad = ev_buf[i].pad;
    if (pad < PAD_COUNT) triggerPad(pad, /*log_to_loop=*/false);
  }

  copier.copy();

  // Flush outside the state transition that dirtied it. A typical loop is a
  // few hundred bytes, so the write is short; a maxed-out 1024-event log is
  // 8 KB and will cost one audible hiccup.
  if (looper.takeDirty()) looper.saveTo(LOOP_FILE);

  UiSnapshot snap;
  snap.state          = looper.state();
  snap.length_ms      = looper.lengthMs();
  snap.position_ms    = looper.positionMs();
  snap.layers         = looper.layerCount();
  snap.muted          = looper.isMuted();
  snap.pad_hits       = pad_hits_frame;
  snap.sample_name    = samples::name(last_pad);
  snap.sample_index   = (uint8_t)samples::index(last_pad);
  snap.sample_count   = (uint8_t)samples::count(last_pad);
  snap.sample_changed = sample_changed_frame;
  ui::publish(snap);

  pad_hits_frame       = 0;
  sample_changed_frame = false;
}
