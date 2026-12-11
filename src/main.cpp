#include <Arduino.h>
#include <LittleFS.h>

#include "AudioTools.h"
#include "AudioTools/AudioCodecs/CodecWAV.h"
#include "AudioTools/AudioLibs/I2SCodecStream.h"
#include "AudioBoard.h"
#include <driver/i2s.h>

#include "buttons.h"
#include "byte_fifo.h"
#include "codec_input.h"
#include "fade_in.h"
#include "guitar_mix.h"
#include "loop_store.h"
#include "looper.h"
#include "pads.h"
#include "pins.h"
#include "samples.h"
#include "ui.h"
#include "velocity.h"
#include "volume.h"

constexpr uint16_t LONG_PRESS_MS = 600;

// The guitar on LINE IN is always heard: loop() reads it from the ADC, mixes it
// with the drums and writes it to the DAC (guitar_mix.h). The pot sets both.
constexpr LineInput GUITAR_INPUT   = LineInput::Line2;
// The ADC's input gain, 0..24 dB. A passive guitar peaked around -5 dBFS at +6
// on the bench (2026-12-08). The OLED meter's clip lamp, and an "in: CLIP" log
// line, say when to lower it.
constexpr int       GUITAR_PGA_DB  = 6;

// The mix. Both are amplitude factors; 0.5 is -6 dB, which leaves headroom for
// a drum hit and a strum landing together.
constexpr float GUITAR_LEVEL = 0.5f;
constexpr float DRUM_LEVEL   = 0.5f;

// The I2S queue: 4 DMA buffers of 64 frames each way, about 6 ms. The guitar
// passes through it, so it is the guitar's delay, and a pad hit's. loop() runs
// once per 64-frame block, every 1.45 ms.
constexpr int    I2S_BUFFERS  = 4;
constexpr int    BLOCK_FRAMES = 64;
constexpr size_t FRAME_BYTES  = 2 * sizeof(int16_t);  // 16-bit stereo
// The codec's I2S port (audio-tools' default port_no).
constexpr i2s_port_t I2S_PORT = I2S_NUM_0;

// Start-up: the output stays silent this long after the first block, while
// the codec and its input settle, then fades up to full over START_FADE_MS.
constexpr uint32_t SAMPLE_RATE    = 44100;
constexpr uint32_t START_HOLD_MS  = 500;
constexpr uint32_t START_FADE_MS  = 1500;

// How much WAV data one copier pass reads. Mono samples come out of the
// converter stereo, so a pass adds up to twice this to the drum queue.
constexpr int COPY_BYTES = 512;

// Bring-up aid: name every input event on serial. Pad hits are otherwise
// silent, which makes "the wiring is dead" and "there is simply no log line"
// impossible to tell apart. Logged here rather than in triggerPad() so
// retriggers coming out of the loop playhead don't spam the console.
constexpr bool LOG_INPUT = true;

// The codec always runs stereo. Sample files are mono to halve their size, so
// a converter sits in front of it and widens whatever the decoder produces —
// which also means an odd stereo file dropped in data/ just works, without
// reconfiguring I2S per hit.
AudioInfo info(SAMPLE_RATE, 2, 16);
FadeIn    start_fade(SAMPLE_RATE * START_HOLD_MS / 1000, SAMPLE_RATE * START_FADE_MS / 1000);
I2SCodecStream out(AudioKitEs8388V1);

// Decoded drum audio waits here, 16-bit stereo, until loop() mixes it with
// the guitar. About 23 ms at most.
ByteFifo<4096> drum_queue;

// The end of the drum chain. A plain Print, so a mono file's format change
// stops at the converter and never reaches the codec, which stays stereo.
class DrumSink : public Print {
public:
  size_t write(uint8_t b) override { return drum_queue.write(&b, 1); }
  size_t write(const uint8_t* data, size_t len) override { return drum_queue.write(data, len); }
  int    availableForWrite() override { return (int)drum_queue.space(); }
};
DrumSink drum_sink;

// Each hit's velocity scales its sample here.
VolumeStream        hit_gain(drum_sink);
LinearVolumeControl gain_is_amplitude;  // velocityGain() already gives the curve
ChannelFormatConverterStream conv(hit_gain);

WAVDecoder wav;
EncodedAudioStream decoder(&conv, &wav);
File audio_file;
StreamCopy copier(decoder, audio_file, COPY_BYTES);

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

// Sets up LINE IN for the ADC. Each register is read back, since a write the
// codec didn't take would otherwise just sound like a dead input.
void startGuitarInput() {
  CodecWrite writes[INPUT_WRITES];
  int n = inputWrites(GUITAR_INPUT, GUITAR_PGA_DB, writes, INPUT_WRITES);
  for (int i = 0; i < n; ++i) {
    uint8_t back = 0;
    if (es8388_write_reg(writes[i].reg, writes[i].value) != 0 ||
        es8388_read_reg(writes[i].reg, &back) != 0 || back != writes[i].value) {
      Serial.printf("pedal: guitar input FAILED at codec reg 0x%02X (wrote 0x%02X, read 0x%02X)\n",
                    writes[i].reg, writes[i].value, back);
      return;
    }
  }
  Serial.printf("pedal: guitar in on LINE IN (%s), input gain +%d dB, mixed with the drums\n",
                GUITAR_INPUT == LineInput::Line1 ? "LIN1" : "LIN2", GUITAR_PGA_DB / 3 * 3);
}

// Bring-up aid: blocks the output queue had no room for. Each one is a 1.45 ms
// gap in the sound, so a steady count means loop() is falling behind.
uint32_t dropped_blocks = 0;

void logDroppedBlocks(uint32_t now) {
  static uint32_t logged = 0, logged_ms = 0;
  if (dropped_blocks != logged && now - logged_ms >= 1000) {
    Serial.printf("audio: %u block(s) dropped so far\n", (unsigned)dropped_blocks);
    logged    = dropped_blocks;
    logged_ms = now;
  }
}

// One block of sound. Waiting for the guitar's next input block is what paces
// loop() at the sample rate. The drum chain is topped up only as far as this
// block needs, then both go out together. Returns the guitar's peak.
uint16_t pumpAudio() {
  static int16_t in[BLOCK_FRAMES * 2], drums[BLOCK_FRAMES * 2], mixed[BLOCK_FRAMES * 2];

  size_t got = 0;
  i2s_read(I2S_PORT, in, sizeof in, &got, pdMS_TO_TICKS(10));
  size_t frames = got / FRAME_BYTES;
  if (frames == 0) return 0;
  size_t want = frames * FRAME_BYTES;

  while (drum_queue.available() < want && drum_queue.space() >= 2 * COPY_BYTES &&
         audio_file && audio_file.available() > 0) {
    if (copier.copy() == 0) break;
  }
  size_t whole      = drum_queue.available() / FRAME_BYTES * FRAME_BYTES;
  size_t drum_bytes = drum_queue.read((uint8_t*)drums, whole < want ? whole : want);

  uint16_t peak = mixBlock(in, frames, GUITAR_LEVEL, drums, drum_bytes / FRAME_BYTES, mixed);
  start_fade.apply(mixed, frames);

  // Never wait for room: a full queue means we're behind, and dropping the
  // block keeps the guitar's delay from growing.
  size_t put = 0;
  i2s_write(I2S_PORT, mixed, want, &put, 0);
  if (put < want) ++dropped_blocks;
  return peak;
}

void play(int pad, uint8_t velocity) {
  if (audio_file) audio_file.close();
  drum_queue.clear();  // a new hit cuts the old one, including what's queued
  audio_file = samples::open(pad);
  if (!audio_file) {
    Serial.printf("pedal: no sample for %s\n", PAD_NAMES[pad]);
    return;
  }
  hit_gain.setVolume(velocityGain(velocity) * DRUM_LEVEL);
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
                pad + 1, PAD_NAMES[pad], velocity, 20.0f * log10f(velocityGain(velocity) * DRUM_LEVEL),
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
  // Room to queue log lines: a full UART otherwise blocks loop() long enough to
  // starve the audio.
  Serial.setTxBufferSize(2048);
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

  // Full duplex: the guitar comes in through the ADC and goes out with the drums.
  auto cfg = out.defaultConfig(RXTX_MODE);
  cfg.copyFrom(info);
  cfg.input_device = GUITAR_INPUT == LineInput::Line1 ? ADC_INPUT_LINE1 : ADC_INPUT_LINE2;
  cfg.buffer_count = I2S_BUFFERS;
  cfg.buffer_size  = BLOCK_FRAMES;  // the legacy IDF driver counts frames
  // The driver would otherwise start the board's SD card over SPI on GPIO
  // 13/14/15 — the pot, FS2 and the spare. There is no card.
  cfg.sd_active = false;
  if (!out.begin(cfg)) {
    Serial.println("pedal: codec init FAILED");
    while (true) delay(1000);
  }
  startGuitarInput();
  copier.setDelayOnNoData(0);  // loop() must never nap: the guitar runs through it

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

  uint16_t input_peak = pumpAudio();
  logDroppedBlocks(now);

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
  snap.input_peak     = input_peak;
  ui::publish(snap);

  pad_hits_frame       = 0;
  sample_changed_frame = false;
}
