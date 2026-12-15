#include "rfm_wobble.hpp"
#include <unistd.h>
#include <utility>
#include "shrub.hpp"
#include "knob_motion_json.hpp"
#include "modulation.hpp"
#include "engine_info.hpp"
#include <array>
#include "factory_catalog.hpp"
#include "native_browser.hpp"
#include "experimental_browser.hpp"
#include "engine_shortcuts.hpp"
#include "native_effects.hpp"
#include <bitset>
#include <cctype>
#include <chrono>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <mutex>
#include <osdialog.h>
#include <rack.hpp>
#include <regex>
#include <thread>
#ifdef _WIN32
#include <filesystem>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <windows.h>
#endif

namespace presetFiles {
#ifdef _WIN32
using Path = std::filesystem::path;
static Path fromUtf8(const std::string& name) { return std::filesystem::u8path(name); }

static int createTemp(Path& path) {
    auto name = path.wstring();
    if (_wmktemp_s(name.data(), name.size() + 1) != 0) return -1;
    path = name;
    return _wopen(path.c_str(), _O_CREAT | _O_EXCL | _O_RDWR | _O_BINARY,
                  _S_IREAD | _S_IWRITE);
}
static int flush(int fd) { return _commit(fd); }
static bool publish(const Path& temporary, const Path& destination, bool replace) {
    return MoveFileExW(temporary.c_str(), destination.c_str(),
                       replace ? MOVEFILE_REPLACE_EXISTING : 0) != 0;
}
static void cleanup(const Path& path) { _wunlink(path.c_str()); }
#else
using Path = std::string;
static Path fromUtf8(const std::string& name) { return name; }
static int createTemp(Path& path) { return mkstemp(path.data()); }
static int flush(int fd) { return fsync(fd); }
static bool publish(const Path& temporary, const Path& destination, bool replace) {
    return replace ? std::rename(temporary.c_str(), destination.c_str()) == 0
                   : link(temporary.c_str(), destination.c_str()) == 0;
}
static void cleanup(const Path& path) { unlink(path.c_str()); }
#endif
}

using namespace rack;
using namespace std::chrono;
extern "C" {
struct FirmwareMachine;
FirmwareMachine *fm_open(const uint8_t *, size_t, const uint8_t *, size_t,
                         uint32_t);
void fm_free(FirmwareMachine *);
void fm_usb(FirmwareMachine *);
bool fm_usb_ready(FirmwareMachine *);
void fm_editor_send(FirmwareMachine *, uint8_t, const uint8_t *, size_t);
size_t fm_editor_reply(FirmwareMachine *, uint8_t, uint8_t *, size_t);
bool fm_clatter_kit(FirmwareMachine *, uint8_t);
uint8_t fm_slot_access(FirmwareMachine *, uint32_t, char *);
bool fm_uart_ready(FirmwareMachine *);
void fm_dream_scene(FirmwareMachine *, uint16_t);
void fm_dream_rack_query(FirmwareMachine *);
bool fm_dream_rack_scene(FirmwareMachine *, int32_t *, int32_t *);
void fm_juno106_slot(FirmwareMachine *, uint16_t);
bool fm_factory_slot(FirmwareMachine *, uint32_t);
int fm_native_factory_slot(const FirmwareMachine *);
size_t fm_tx(FirmwareMachine *, uint8_t *, size_t);
void fm_byte(FirmwareMachine *, uint8_t);
void fm_usb_byte(FirmwareMachine *, uint8_t);
void fm_enable_audio_input(FirmwareMachine *);
void fm_audio_input(FirmwareMachine *, const int16_t *, size_t);
void fm_enc(FirmwareMachine *, uint8_t, int32_t);
void fm_key(FirmwareMachine *, uint8_t, bool);
int fm_step(FirmwareMachine *, const int16_t **);
size_t fm_snapshot(FirmwareMachine *, const uint8_t **);
void fm_lcd(FirmwareMachine *, uint16_t *);
size_t fm_baud_preset_name(const FirmwareMachine *, uint8_t, uint8_t *);
int fm_baud_import_bank(FirmwareMachine *, const uint8_t *, size_t);
int fm_choral_fx_state(const FirmwareMachine *);
uint8_t fm_felucca_fx_layout(const FirmwareMachine *);
uint16_t fm_felucca_fx_view(const FirmwareMachine *);
void fm_felucca_fx_cancel(FirmwareMachine *);
bool fm_felucca_fx_drag(FirmwareMachine *, uint16_t, uint8_t, int32_t);
uint8_t fm_mixer_slider_columns(uint8_t);
bool fm_mixer_slider_drag(FirmwareMachine *, uint8_t, uint16_t, uint8_t, uint8_t, int32_t);
bool fm_baud_fx_detail(const FirmwareMachine *);
uint32_t fm_baud_fx_view(const FirmwareMachine *);
bool fm_baud_fx_click(FirmwareMachine *, uint32_t, uint8_t);
int fm_april_sample_name(const FirmwareMachine *, uint8_t, uint8_t *);
int fm_april_home_view(const FirmwareMachine *);
int fm_bubba_track(const FirmwareMachine *);
bool fm_bubba_panel_ready(FirmwareMachine *);
bool fm_bubba_mailbox_idle(const FirmwareMachine *);
bool fm_bubba_note_waiting(const FirmwareMachine *);
bool fm_bubba_fast_silence(FirmwareMachine *);
}
Plugin *pluginInstance;
struct Event {
  int type, id, value;
};
struct Frame {
  float l, r;
  Frame(float left = 0, float right = 0) : l(left), r(right) {}
};
struct EncoderQuantity : engine::ParamQuantity {
  // Rack's knob uses relative gestures for unbounded quantities. Store their
  // position on a ring so every detent stays exactly representable as a float.
  static constexpr int period = 65536;
  static int position(float value) {
    if (!std::isfinite(value)) return 0;
    const float integral = std::round(value);
    if (integral >= -period / 2 && integral < period / 2) return int(integral);
    const int rounded = int(std::remainder(integral, float(period)));
    return rounded == period / 2 ? -period / 2 : rounded;
  }
  static int difference(int current, int previous) {
    const int delta = current - previous;
    if (delta > period / 2) return delta - period;
    if (delta < -period / 2) return delta + period;
    return delta;
  }
  void setValue(float value) override {
    engine::ParamQuantity::setValue(position(value));
  }
};
// The USB endpoint name identifies the FM-1 model, not its running firmware.
struct FM1PerformanceInput : midi::InputQueue {
  std::atomic<bool> physicalFM1{false};
  std::atomic<unsigned> selection{0};

  static bool isPhysicalFM1(const std::string& name) {
    const auto lower = string::lowercase(name);
    return lower == "clipper" || lower.find("m-vave fm-1") != std::string::npos;
  }

  void setDeviceId(int id) override {
    midi::InputQueue::setDeviceId(id);
    const int selectedId = getDeviceId();
    physicalFM1 = selectedId >= 0 && isPhysicalFM1(getDeviceName(selectedId));
    ++selection;
  }
};

struct FM1 : Module {
  std::unique_ptr<RfmPlayer> rfmWobble;
  std::atomic<bool> hostPresetNavigation{false};
  // Read and changed under the slot guard.
  bool expansionRuntime = false;
  static constexpr const char* afterHostName = "After Images Host Runtime";
  static constexpr const char* kickHostName = "FM-Kick Host Runtime";
  static constexpr const char* clipperHostName = "Clipper Host Runtime";
  static constexpr const char* rfmWobbleName = "Wobble Host Audition";
  static constexpr const char* rfmAfterName = "After Images STRINGS Host Audition";
  static constexpr const char* rfmAfterSavedName = "After Images Saved Patch Host Audition";
  static constexpr const char* ghoulHostName = "GHOULBOX 2.4 Host Runtime";
  static constexpr const char* sidouHostName = "SIDOU 2.0.0 Host Runtime";
  static constexpr const char* ambHostName = "AMB-1 1.3.2 Host Runtime";
  static constexpr const char* pollyHostName = "Polly 0.6.4 Host Runtime";
  static bool isAppHost(const std::string &label) {
    return label == ambHostName || label == pollyHostName;
  }
  static constexpr const char* choralHostName = "ChoralRoot 0.46 Host";
  static constexpr const char* choralHostAsset = "res/choralroot-0.46-clean.rfm1";
  struct HostCandidate { const char* label; const char* hardware; const char* host; };
  struct ExpansionHost { const char* key; const char* label; const char* file; uint32_t contentHash; };
  static constexpr ExpansionHost expansionHosts[] = {
#include "expansion_hosts.inc"
  };
  static const ExpansionHost* expansionHostNamed(const std::string& label) {
    const auto* found = std::find_if(std::begin(expansionHosts), std::end(expansionHosts),
        [&](const auto& candidate) { return label == candidate.label; });
    return found == std::end(expansionHosts) ? nullptr : found;
  }
  static constexpr HostCandidate hostCandidates[] = {
    {"X0X 1.3 Host Audition","X0X 1.3.fwsc","x0x-1.3.rfm1"},
    {"hortator-1.0.1 Host Audition","hortator-1.0.1.fwsc","hortator-1.0.1.rfm1"},
    {"freitakt-1.0.1 Host Audition","freitakt-1.0.1.fwsc","freitakt-1.0.1.rfm1"},
    {"dungeon-tracker-1.5 Host Audition","dungeon-tracker-1.5.fwsc","dungeontracker-1.5.rfm1"},
    {kickHostName, "fm-kick-0.5.1.fwsc", "fmkick-0.5.1-rack.rfm1"},
    {clipperHostName,"Clipper 1.3.1.fwsc","clipper-1.3.1.rfm1"},
    {sidouHostName,"sidou-2.0.0.fwsc","sidou-2.0.0.rfm1"},
    {ghoulHostName,"GHOULBOX 2.4.fwsc","ghoulbox-2.4.rfm1"},
    {ambHostName,"AMB-1 1.3.2.fwsc","amb-1.3.2-rack.rfm1"},
    {pollyHostName,"polly-0.6.4.fwsc","polly-0.6.4-rack.rfm1"},
    {"FMini-1 Host Audition","FMini-1 2.6.0.fwsc","fmini-2.6.0.rfm1"},
    {"Melodee Host Audition","Melodee 1.6.1.fwsc","melodee-1.6.1.rfm1"},
    {"Mutable Dreams Host Audition","Mutable Dreams 2.4.fwsc","mutabledreams-2.4.rfm1"},
    {"baile-0.3 Host Audition", "baile-0.3.fwsc", "baile-0.3.rfm1"},
    {"fm-kick-0.5.1 Host Audition", "fm-kick-0.5.1.fwsc", "fmkick-0.5.1.rfm1"},
    {"fmlarynx-0.4.2 Host Audition", "fmlarynx-0.4.2.fwsc", "fmlarynx-0.4.2.rfm1"},
    {"gabberkix-1.1.0 Host Audition", "gabberkix-1.1.0.fwsc", "gabberkix-1.1.0.rfm1"},
    {"GR!MM 2.0.2 Host Audition", "GR!MM 2.0.2.fwsc", "grimm-2.0.2.rfm1"},
    {"omni-0.5 Host Audition", "omni-0.5.fwsc", "fomni-0.5.rfm1"},
    {"SLOOP 2.8.5 Host Audition", "SLOOP 2.8.5.fwsc", "sloop-2.8.5.rfm1"},
    {"tekstuur-2.0 Host Audition", "tekstuur-2.0.fwsc", "tekstuur-2.0.rfm1"},
  };

  enum { CV, GATE = 4, CLOCK = 8, RESET, AUDIO, INPUTS };
  enum { OUTPUTS = 8 };
  enum { BUTTON = 5, SLOT_MIX = 10, CROSSFADE = 16, PARAMS };
  enum MixControl { LEVEL, PAN, MUTE };
  static int mixParam(int slot, MixControl control) {
    return SLOT_MIX + 3 * slot + control;
  }
  static bool mixRecordable(int id) {
    return id >= SLOT_MIX && id <= CROSSFADE && (id - SLOT_MIX) % 3 != MUTE;
  }
  std::mutex mixMotionGuard;
  std::array<knob_motion::Timeline, CROSSFADE-SLOT_MIX+1> mixLoops;
  std::array<double, CROSSFADE-SLOT_MIX+1> mixPhase{};
  std::atomic<unsigned> mixPlaying{0};
  double mixElapsedMs = 0;
  static unsigned mixBit(int id) { return 1u << (id-SLOT_MIX); }
  bool pauseMix(int id) {
    std::lock_guard<std::mutex> lock(mixMotionGuard);
    return mixPlaying.fetch_and(~mixBit(id)) & mixBit(id);
  }
  void playMix(int id, knob_motion::Timeline take = {}) {
    std::lock_guard<std::mutex> lock(mixMotionGuard);
    const int i = id-SLOT_MIX;
    if (take.valid()) {
      mixLoops[i] = std::move(take);
      mixPhase[i] = 0;
    }
    if (!mixLoops[i].points.empty()) mixPlaying |= mixBit(id);
  }
  void clearMix(int id) {
    std::lock_guard<std::mutex> lock(mixMotionGuard);
    mixPlaying &= ~mixBit(id);
    mixLoops[id-SLOT_MIX] = {};
  }
  void advanceMix(double sampleTime) {
    if (!mixPlaying.load(std::memory_order_relaxed)) { mixElapsedMs = 0; return; }
    mixElapsedMs += sampleTime * 1000.;
    if (mixElapsedMs < 1.) return;
    std::unique_lock<std::mutex> lock(mixMotionGuard,std::try_to_lock);
    if (!lock) return;
    const unsigned active = mixPlaying.load();
    for (int id=SLOT_MIX; id<=CROSSFADE; ++id) {
      if (!(active & mixBit(id))) continue;
      const int i = id-SLOT_MIX;
      const auto &loop = mixLoops[i];
      const int position = loop.at(static_cast<uint32_t>(mixPhase[i]));
      auto *q = getParamQuantity(id);
      params[id].setValue(rescale(float(position),0.f,4096.f,q->minValue,q->maxValue));
      mixPhase[i] = std::fmod(mixPhase[i]+mixElapsedMs,loop.durationMs);
    }
    mixElapsedMs = 0;
  }
  float smoothedLevel=1.f, smoothedPan=0.f, smoothedMute=1.f, smoothedCrossfade=0.f;
  Frame previousSynth{}, replacementTail{};
  float replacementMix = 0.f;
  float meterPeak = 0.f;
  unsigned meterSamples = 0;
  std::atomic<float> meterVoltage{0.f};
  std::mutex guard;
  FirmwareMachine *core = nullptr;
  std::vector<uint8_t> package;
  std::string name = "Load firmware", status = "SD: load firmware";
  std::array<uint16_t, 57600> lcd{};
  uint32_t baudFxView = 0;
  int aprilHomeView = -1;
  uint16_t feluccaFxView = 0;
  struct FeluccaValue {
    uint8_t track = 0;
    uint8_t knob = 0;
    uint8_t raw = 0;
    int slices = 0;
    bool sent = false;
  } feluccaValue;
  const char *feluccaNotice = "";
  bool baudFxDetail = false;
  std::array<int, 3> shortcutDown{{-1, -1, -1}};
  std::array<int, 3> shortcutTapSlices{};
  std::array<int, 3> shortcutMinimumSlices{};
  std::array<bool, 3> shortcutReleased{};
  const engine_shortcuts::Actions *shortcutProfile = nullptr;
  std::atomic<int> shortcutPage{0};
  native_effects::Access effectAccess{native_effects::Unavailable, -1};
  bool effectsRequested = false, effectsHeld = false;
  int effectsKey = -1, effectsSlices = 0;
  int effectsEditorWait = 0;
  dsp::RingBuffer<Event, 2048> events;
  dsp::RingBuffer<Frame, 16384> audio;
  struct MidiPacket {
    uint8_t data[3];
    uint8_t size;
  };
  dsp::RingBuffer<MidiPacket, 256> firmwareMidi;
  bool usbAttached = false;
  bool usbMidiInput = false;
  std::atomic<bool> nativeAudioInput{false};
  std::atomic<unsigned> stereoInputSlots{3};
  std::array<std::atomic<float>,2> stereoInputTrim{{1.f,1.f}};
  float smoothedInputTrim=1.f;
  void setStereoInputTrim(int slot,float value) {
    if (std::isfinite(value)) stereoInputTrim[slot].store(clamp(value,0.f,1.f),std::memory_order_relaxed);
  }
  bool stereoInputEnabled(int slot) const { return stereoInputSlots.load() & (1u << slot); }
  void toggleStereoInput(int slot) { stereoInputSlots.fetch_xor(1u << slot); }
  dsp::RingBuffer<Frame, 2048> audioInput;
  Frame previousAudioInput;

  std::atomic<bool> stop{false};
  std::atomic<unsigned> generation{0};
  unsigned seen = 0;
  std::thread worker;
  std::array<int, 4> held{{-1, -1, -1, -1}};
  std::array<int, 5> lastKnob{};
  bool hadEncoderFocus = false;
  std::array<bool, 5> lastButton{};
  dsp::SchmittTrigger timing[2];
  float phase = 0;
  Frame a{}, b{};
  std::atomic<int> channel{0}, fifth{0};
  std::atomic<bool> followSloopBrowser{true}, sloopLoaded{false};
  std::atomic<bool> followBubbaTrack{true}, bubbaLoaded{false};
  std::atomic<int> bubbaChannel{-1};
  int bubbaRecall = -1, bubbaReadBudget = 0;
  // -2 uses the melodic channel. -1 means the firmware drum channel is Off.
  std::atomic<int> sloopBrowserChannel{-2};
  std::atomic<int> clockMHz{240};
  FM1PerformanceInput midiInput;
  enum ClipperProfile { FirmwareCC, ClipperMacros, ClipperHybridHome, ClipperSampleHome, ClipperAnalogHome, ClipperWaveHome };
  std::atomic<int> clipperProfile{ClipperHybridHome};
  unsigned observedPerformanceDevice = ~0u;
  int observedPerformanceProfile = FirmwareCC;
  std::array<std::array<int,4>,16> clipperCCValues{};
  midi::Output midiOutput;
  midi::Message inputMessage;
  bool pendingMidiInput = false;
  std::atomic<bool> usbOutputEnabled{false};
  std::atomic<int> cvRoute[4]{};
  std::array<std::atomic<uint32_t>, modulation::routeCount> modRoutes{};
  std::atomic<uint32_t> activeModRoutes{0};
  std::array<bool, modulation::sourceCount> sourceHigh{};
  static constexpr unsigned defaultInputModes = 0xf0;
  std::atomic<unsigned> inputGateModes{defaultInputModes};
  int observedInputModes = -1;
  unsigned inputHeldDuringChange = 0;

  bool inputIsGate(int jack) const { return inputGateModes.load() & (1u << jack); }
  void toggleInputMode(int jack) { inputGateModes.fetch_xor(1u << jack); }
  std::string inputModeLabel(int jack) const {
    return std::to_string(jack + 1) + (inputIsGate(jack) ? " Gate" : " CV");
  }
  std::array<uint32_t, modulation::routeCount> noteRouteWords{};
  std::array<int, modulation::routeCount> routeNotes{};
  std::array<unsigned, 2> modGateGeneration{};
  bool modSourcesWereActive = false;
  std::array<int, 5> modEncoderPosition{};
  int modEncoderTimer = 0;
  modulation::Notes deliveredGateNotes{};
  bool gateNotesReady = false;
  std::array<std::bitset<128>, 16> midiHeld{};

  modulation::Route modulationRoute(int index) const {
    return modulation::Route::unpack(modRoutes[index].load(std::memory_order_relaxed));
  }
  void setModulationRoute(int index, const modulation::Route& route) {
    modRoutes[index].store(route.pack(), std::memory_order_relaxed);
    const uint32_t bit = 1u << index;
    if (route.target == modulation::Off)
      activeModRoutes.fetch_and(~bit, std::memory_order_release);
    else
      activeModRoutes.fetch_or(bit, std::memory_order_release);
  }
  void evaluateModulation(const std::array<float, modulation::sourceCount>& voltages,
                          unsigned modes, unsigned suppressed, const FM1* other, modulation::Values& values) {
    auto active = activeModRoutes.load(std::memory_order_acquire);
    if (!active) {
      if (modSourcesWereActive) {
        noteRouteWords.fill(0);
        sourceHigh.fill(false);
        modSourcesWereActive = false;
      }
      return;
    }
    modSourcesWereActive = true;
    const std::array<unsigned, 2> currentGeneration = {
        generation.load(), other ? other->generation.load() : 0};
    for (int i = 0; i < modulation::sourceCount; ++i)
      sourceHigh[i] = !(suppressed & (1u << i)) &&
          (sourceHigh[i] ? voltages[i] > .1f : voltages[i] >= 1.f);
    auto routes = active;
    while (routes) {
      const int i = __builtin_ctz(routes);
      routes &= routes - 1;
      const auto route = modulationRoute(i);
      if (route.target <= modulation::Off || route.target >= modulation::NoteA)
        continue;
      const bool digital = modes & (1u << route.source);
      const float source = digital ? float(sourceHigh[route.source])
                                   : clamp(voltages[route.source], -10.f, 10.f);
      const float depth = route.depth * .01f;
      if (route.target == modulation::PitchA || route.target == modulation::PitchB)
        values.sum[route.target] += source * depth;
      else
        values.sum[route.target] += (digital ? source : source * .1f) * depth;
    }
    for (int i = 0; i < modulation::routeCount; ++i) {
      const uint32_t word = (active & (1u << i)) ? modRoutes[i].load(std::memory_order_relaxed) : 0;
      const auto route = modulation::Route::unpack(word);
      if (route.target != modulation::NoteA && route.target != modulation::NoteB) {
        noteRouteWords[i] = 0;
        continue;
      }
      const int slot = route.target == modulation::NoteB;
      const FM1* engine = slot ? other : this;
      if (!engine || !engine->firmwareLoaded || !sourceHigh[route.source]) {
        noteRouteWords[i] = 0;
        continue;
      }
      if (noteRouteWords[i] != word || currentGeneration[slot] != modGateGeneration[slot]) {
        const int channel = route.channel < 0 ? engine->pitchGateChannel() : route.channel;
        const float offset = clamp(values.sum[slot ? modulation::PitchB : modulation::PitchA], -5.f, 5.f);
        const int note = clamp(route.note + int(std::lround(12.f * offset)), 0, 127);
        noteRouteWords[i] = word;
        routeNotes[i] = channel < 0 ? -1 : channel * 128 + note;
      }
      values.notes[slot][i + 4] = routeNotes[i];
    }
    modGateGeneration = currentGeneration;
  }
  std::unique_ptr<FM1> secondOwner;
  std::atomic<FM1 *> secondSlot{nullptr};
  std::atomic<bool> firmwareLoaded{false};
  std::atomic<int> editorSlot{0};
  std::atomic<int> slotHighlight{0};
  std::atomic<bool> slotChooser{false};
  const bool nestedEngine;
  // Each bit is an engine that receives this physical pitch/gate lane.
  std::array<std::atomic<int>, 4> laneSlots;
  std::atomic<bool> explicitPitchRouting{false};
  bool hadPanelFocus = true;
  int lastSlotSelect = 0;
  std::atomic<int> lastShrubProgram{-1};
  std::atomic<bool> localPresetCatalog{false};

  FM1 *ensureSecondSlot() {
    if (!secondOwner) {
      secondOwner.reset(new FM1(true));
      secondOwner->routes[0] = 0;
      secondOwner->routes[1] = 1;
      secondSlot.store(secondOwner.get());
    }
    return secondOwner.get();
  }
  FM1 *focusedEngine() {
    auto *other = secondSlot.load();
    return editorSlot == 1 && other ? other : this;
  }
  void setPitchRoute(int lane, int mask) {
    auto* other = secondSlot.load();
    if (!explicitPitchRouting && !(other && other->firmwareLoaded.load()))
      for (auto& assignment : laneSlots)
        assignment = 1;
    laneSlots[lane] = mask;
    explicitPitchRouting = true;
  }
  int matrixValue(int row, int slot) {
    auto* other = secondSlot.load();
    if (row < 4) {
      if (!explicitPitchRouting && !(other && other->firmwareLoaded.load()))
        return slot == 0;
      return (laneSlots[row].load() & (1 << slot)) != 0;
    }
    auto* engine = slot == 0 ? this : other;
    return engine ? engine->routes[row - 4].load() : 0;
  }
  void toggleMatrixCell(int row, int slot) {
    if (row < 4) {
      const int mask = matrixValue(row, 0) | (matrixValue(row, 1) << 1);
      setPitchRoute(row, mask ^ (1 << slot));
    } else {
      auto* engine = slot == 0 ? this : ensureSecondSlot();
      const int pair = row - 4;
      engine->routes[pair] = engine->routes[pair] ? 0 : 1;
    }
  }
  void openSlotChooser() {
    slotHighlight = editorSlot.load();
    slotChooser = true;
  }
  void enterSlot(int slot) {
    if (slot == 1)
      ensureSecondSlot();
    editorSlot = slot == 1 ? 1 : 0;
    slotChooser = false;
  }
  int cvSteps[4]{};
  std::string directory, setupPath;
  std::atomic<bool> restoreFactoryBrowser{false};
  struct BankEntry {
    bool factoryBrowserEntry = false;
    std::vector<uint8_t> bytes, flash, hostFlash;
    uint32_t contentHash = 0;
    int hostPreset = -1;
    const native_browser::Profile* profile = nullptr;
    int midiChannel = -1;
    bool userPresetsReady = false;
  };
  std::map<std::string, BankEntry> bank;
  std::string bankKey;
  std::atomic<bool> shrub{false}, picking{false};
  std::atomic<int> browseDelta{0}, program{-1};
  std::atomic<bool> confirm{false};
  std::atomic<unsigned> panelKeys{0};
  int panelPulse[14]{};
  std::atomic<unsigned> longPanelKeys{0};
  const native_browser::Profile *nativeCatalog = nullptr;
  int selectedNative = -1;
  int selectedExperimentalAction = 0;
  Event experimentalSelection{};
  experimental_browser::Command experimentalCommand{};
  int experimentalWait = 0, padNote = -1, padSlices = 0;
  const char *experimentalMessage = "";
  void advanceExperimental() {
    using namespace experimental_browser;
    if (padNote >= 0 && --padSlices == 0) {
      for (int byte : {0x89, padNote, 0}) fm_byte(core, byte);
      padNote = -1;
    }
    if (!experimentalSelection.type) return;
    const auto action = experimentalSelection.type;
    const auto id = experimentalSelection.id;
    const auto engine = nativeCatalog->fingerprint;
    auto finish = [&](const char *message) {
      if (!*message) {
        selectedNative = id;
        selectedExperimentalAction = action;
      }
      experimentalMessage = message;
      experimentalSelection = {};
      experimentalCommand = {};
    };
    if (--experimentalWait <= 0) {
      finish("Firmware did not confirm");
      return;
    }
    if (action == Program || action == Loop || action == Pad) {
      if (!fm_uart_ready(core)) return;
      if (action == Pad) {
        if (padNote >= 0)
          for (int byte : {0x89, padNote, 0}) fm_byte(core, byte);
        for (int byte : {0x99, id, 105}) fm_byte(core, byte);
        padNote = id;
        padSlices = 1200;
      } else {
        fm_byte(core, 0xc0 | (action == Program ? channel.load() : 9));
        fm_byte(core, id);
      }
      finish("");
      return;
    }
    if (!experimentalCommand.opcode) {
      if (!usbAttached) {
        fm_usb(core);
        usbAttached = true;
      }
      if (!fm_usb_ready(core)) return;
      experimentalCommand = command(engine, action, id);
      if (action == Sample) experimentalCommand = {15, {}, 0};
      if (action == Project) experimentalCommand.data[0] = 2;
      const auto &cmd = experimentalCommand;
      fm_editor_send(core, cmd.opcode, cmd.data.data(), cmd.size);
      return;
    }
    const auto &cmd = experimentalCommand;
    uint8_t reply[512]{};
    const auto size = fm_editor_reply(core, cmd.opcode, reply, sizeof(reply));
    if (!size) return;
    if (action == Project) {
      if (size < 3 || reply[0] != cmd.data[0] || reply[1] != id) return;
      if (!reply[2]) finish("Empty project");
      else if (size >= 4 && reply[3]) finish("Stop playback first");
      else if (cmd.data[0] == 2) {
        experimentalCommand.data[0] = 0;
        fm_editor_send(core, cmd.opcode, cmd.data.data(), cmd.size);
      } else finish("");
    } else if (action == Sample && cmd.opcode == 15) {
      if (!samplePresent(reply, size, id)) finish("Empty sample");
      else {
        experimentalCommand = command(engine, action, id);
        fm_editor_send(core, cmd.opcode, cmd.data.data(), cmd.size);
      }
    } else if (action == Kit && cmd.opcode == 2) {
      if (size != 4 || reply[0] != 1 || reply[1] != SloopDrumChannel ||
          reply[2] > 16 || reply[3] != ValueZero) return;
      sloopBrowserChannel = int(reply[2]) - 1;
      finish("");
    } else if (action == Kit || action == Sample) {
      if (size == cmd.size && std::equal(reply, reply + size, cmd.data.begin())) {
        if (action == Kit) {
          experimentalCommand = {2, {1, SloopDrumChannel}, 2};
          fm_editor_send(core, cmd.opcode, cmd.data.data(), cmd.size);
        } else finish("");
      }
    } else if (engine == Choral) {
      if (cmd.opcode == 76 && reply[0] == 0) {
        // Device Manager recall leaves the native inactivity timer running.
        // A Rack preset click is screen activity, like turning PRESETS.
        experimentalCommand = {74, {1}, 1};
        fm_editor_send(core, cmd.opcode, cmd.data.data(), cmd.size);
        return;
      }
      finish(reply[0] == 0 ? "" : reply[0] == 3 ? "Close Edit or Save" : "Sound unavailable");
    } else if (size >= 2) {
      const bool confirmed = reply[0] == cmd.data[0] && reply[1] == cmd.data[1];
      if (confirmed && engine == Sloop && action == Sound) sloopBrowserChannel = -2;
      finish(confirmed ? "" : "Select a synth track");
    }
  }
  enum class UserSoundJob { Idle, Read, SaveNew, Replace, Load, Import, Export };
  struct UserSoundEntry {
    bool occupied = false;
    std::string name;
  };
  static constexpr int userSoundCapacity = 32;
  std::array<UserSoundEntry,userSoundCapacity> userSounds{}, scanSounds{};
  UserSoundJob userSoundJob = UserSoundJob::Idle;
  bool userSoundsReady = false;
  int userSoundSlot = -1, userSoundScanned = 0, selectedUserSound = -1;
  uint8_t userSoundOpcode = 0;
  steady_clock::time_point userSoundDeadline;
  std::string userSoundNewName, userSoundStatus, userPresetName;
  std::vector<uint8_t> userLibraryRecord;
  bool userLibrarySave = false, userLibraryReplace = false, userLibraryWrite = false;
  bool legacyUserPresetsPending = false;
  int legacyUserPresetCursor = -1;
  bool migratingUserPreset = false;

  std::string userSoundFolder() const {
    if (!hasUserSoundBank()) return "";
    const auto profile = nativeCatalog->fingerprint == 2339798705u ? "clipper-1.3.1" : "felucca-1.8.3";
    return asset::user(std::string("EFM Rack/Sounds/") + profile);
  }

  static std::string librarySoundPath(const std::string& directory, const std::string& name) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string filename;
    for (unsigned char byte : string::lowercase(name)) {
      filename += digits[byte >> 4];
      filename += digits[byte & 15];
    }
    return directory + "/" + filename + ".efmsound";
  }

  static bool validLibraryRecord(const std::vector<uint8_t>& data) {
    return data.size() >= 40 && data.size() <= 512 && data[1] == 1 &&
        std::all_of(data.begin(),data.end(),[](uint8_t value) { return value < 128; });
  }

  static std::string recordName(const std::vector<uint8_t>& data) {
    if (!validLibraryRecord(data)) return "";
    const auto end = std::find(data.begin()+3,data.end(),uint8_t(0));
    if (end == data.end() || end-(data.begin()+3)>12) return "";
    const std::string name(data.begin()+3,end);
    if (!std::all_of(name.begin(),name.end(),[](unsigned char c) { return c >= 32 && c <=126; }))
      return "";
    return name;
  }

  static std::vector<uint8_t> readLibrarySound(const std::string& path,uint32_t fingerprint) {
    std::ifstream file(presetFiles::fromUtf8(path),std::ios::binary|std::ios::ate);
    if (!file || file.tellg() <= 9 || file.tellg() > 521) return {};
    std::vector<uint8_t> data(size_t(file.tellg()));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(data.data()),data.size())) return {};
    const std::array<uint8_t,9> header{'E','F','M','S',1,
        uint8_t(fingerprint),uint8_t(fingerprint>>8),uint8_t(fingerprint>>16),uint8_t(fingerprint>>24)};
    if (!std::equal(header.begin(),header.end(),data.begin())) return {};
    data.erase(data.begin(),data.begin()+header.size());
    return validLibraryRecord(data) ? data : std::vector<uint8_t>{};
  }

  static bool writeLibrarySound(const std::string& path, uint32_t fingerprint,
                                const std::vector<uint8_t>& record, bool replace) {
    auto temporary = presetFiles::fromUtf8(path + ".XXXXXX");
    const int fd = presetFiles::createTemp(temporary);
    if (fd < 0) return false;
    const std::array<uint8_t,9> header{'E','F','M','S',1,
        uint8_t(fingerprint),uint8_t(fingerprint>>8),uint8_t(fingerprint>>16),uint8_t(fingerprint>>24)};
    const bool written = write(fd,header.data(),header.size()) == ssize_t(header.size()) &&
        write(fd,record.data(),record.size()) == ssize_t(record.size()) && presetFiles::flush(fd)==0;
    const bool closed = close(fd)==0;
    const bool ok = written && closed && (!replace || system::exists(path)) &&
        presetFiles::publish(temporary, presetFiles::fromUtf8(path), replace);
    presetFiles::cleanup(temporary);
    return ok;
  }

  static std::vector<uint8_t> renamedLibraryRecord(const std::vector<uint8_t>& record,
                                                    const std::string& oldName,
                                                    const std::string& newName) {
    auto result = record;
    result[0] = 0; // Native slot index is incidental.
    result.erase(result.begin()+3,result.begin()+3+oldName.size());
    result.insert(result.begin()+3,newName.begin(),newName.end());
    return result;
  }

  static bool migrateLibrarySound(const std::string& dir,uint32_t fingerprint,
                                  const std::vector<uint8_t>& record) {
    const auto originalName = recordName(record);
    if (originalName.empty()) return false;
    const auto normalized = renamedLibraryRecord(record,originalName,string::lowercase(originalName));
    // Keep an exact receipt so reopening an older patch won't revive a deliberately replaced sound.
    uint64_t hash = 14695981039346656037ull;
    for (uint8_t byte : normalized) hash = (hash ^ byte) * 1099511628211ull;
    const auto receipts = dir + "/.migrated";
    system::createDirectories(receipts);
    std::string receipt;
    for (int index = 0; index < 1000; ++index) {
      receipt = receipts + "/" + std::to_string(hash) + "-" + std::to_string(index);
      if (readLibrarySound(receipt,fingerprint) == normalized) return true;
      if (!system::exists(receipt)) break;
      if (index == 999) return false;
    }
    for (int variant = 1; variant < 1000; ++variant) {
      const auto suffix = variant == 1 ? std::string{} : " " + std::to_string(variant);
      const auto name = originalName.substr(0,12-suffix.size()) + suffix;
      const auto path = librarySoundPath(dir,name);
      const auto candidate = renamedLibraryRecord(record,originalName,name);
      if (!system::exists(path) && writeLibrarySound(path,fingerprint,candidate,false))
        return writeLibrarySound(receipt,fingerprint,normalized,false) ||
               readLibrarySound(receipt,fingerprint) == normalized;
      const auto existing = readLibrarySound(path,fingerprint);
      const auto existingName = recordName(existing);
      if (!existingName.empty() &&
          renamedLibraryRecord(existing,existingName,name) == candidate)
        return writeLibrarySound(receipt,fingerprint,normalized,false) ||
               readLibrarySound(receipt,fingerprint) == normalized;
      if (!system::exists(path)) return false;
    }
    return false;
  }

  void serviceUserLibraryWrite() {
    std::unique_lock<std::mutex> lock(guard,std::try_to_lock);
    if (!lock || !userLibraryWrite) return;
    const auto version = generation.load();
    const auto dir = userSoundFolder();
    const auto record = userLibraryRecord;
    const auto fingerprint = nativeCatalog->fingerprint;
    const auto name = userSoundNewName;
    const bool replace = userLibraryReplace;
    const bool migration = migratingUserPreset;
    userLibraryWrite = false;
    lock.unlock();

    bool ok = false;
    if (!dir.empty() && recordName(record) == name) {
      system::createDirectories(dir);
      ok = migration ? migrateLibrarySound(dir,fingerprint,record) :
           writeLibrarySound(librarySoundPath(dir,name),fingerprint,record,replace);
    }
    lock.lock();
    if (generation != version) return;
    if (migration) {
      migratingUserPreset = false;
      if (!ok) legacyUserPresetCursor = -1;
      userSoundStatus = ok ? "" : "Preset import failed";
    } else {
      if (ok && userSoundJob == UserSoundJob::SaveNew && selectedUserSound == userSoundSlot)
        userPresetName = name;
      userSoundStatus = ok ? "Saved to sound library" :
          userSoundJob == UserSoundJob::Export ? "Library copy failed" : "Saved locally; library write failed";
    }
    userSoundJob = UserSoundJob::Idle;
    userSoundOpcode = 0;
  }

  bool hasUserSoundBank() const {
    return !rfmWobble && nativeCatalog && (nativeCatalog->fingerprint == 2339798705u ||
                             nativeCatalog->fingerprint == 366094792u);
  }

  bool requestUserSound(UserSoundJob job, int slot = -1, const std::string& name = "") {
    if (!core || !hasUserSoundBank() || job == UserSoundJob::Idle ||
        (userSoundJob != UserSoundJob::Idle &&
          !(userSoundJob == UserSoundJob::Read && !migratingUserPreset && job == UserSoundJob::SaveNew)) ||
        ((job == UserSoundJob::Load || job == UserSoundJob::Replace || job == UserSoundJob::Export) &&
          (slot < 0 || slot >= userSoundCapacity)) ||
        ((job == UserSoundJob::SaveNew || job == UserSoundJob::Replace) &&
          (name.empty() || name.size() > 12 || !std::any_of(name.begin(),name.end(),
              [](char c) { return c != ' '; }) ||
            !std::all_of(name.begin(), name.end(), [](unsigned char c) { return c >= 32 && c <= 126; }))))
      return false;

    if (job == UserSoundJob::Load || job == UserSoundJob::Import)
      invalidateMotionTarget();
    if (userSoundJob == UserSoundJob::Idle) {
      userSoundScanned = 0;
      userSoundOpcode = 0;
    }
    userLibrarySave = userLibraryReplace = false;
    userLibraryRecord.clear();
    userSoundSlot = slot;
    userSoundNewName = name;
    userSoundJob = job;
    userSoundStatus = job == UserSoundJob::Read ? "Reading sounds…" :
        (job == UserSoundJob::Load || job == UserSoundJob::Import) ? "Loading…" : "Saving…";
    userSoundDeadline = steady_clock::now() + seconds(4);
    return true;
  }

  void storeUserSound() {
    userSoundOpcode = 19;
    for (uint8_t byte : {0xf0, 0x7d, 0x46, 0x4c, 19}) fm_usb_byte(core, byte);
    fm_usb_byte(core, uint8_t(userSoundSlot));
    for (uint8_t byte : userSoundNewName) fm_usb_byte(core, byte);
    fm_usb_byte(core, 0xf7);
  }

  void importLibrarySound() {
    const auto empty = std::find_if(userSounds.begin(),userSounds.end(),
        [](const auto& entry) { return !entry.occupied; });
    if (empty == userSounds.end()) {
      userSoundStatus = "Local bank full";
      userSoundJob = UserSoundJob::Idle;
      userSoundOpcode = 0;
      return;
    }
    userSoundSlot = int(empty-userSounds.begin());
    userSoundOpcode = 18;
    for (uint8_t byte : {0xf0,0x7d,0x46,0x4c,18}) fm_usb_byte(core,byte);
    fm_usb_byte(core,uint8_t(userSoundSlot));
    const bool felucca = nativeCatalog->fingerprint == 366094792u;
    const size_t end = 4 + userSoundNewName.size() + 2 * 114 + 32;
    for (size_t i=2; i<userLibraryRecord.size(); ++i) {
      // Felucca GET omits the 16 grid bytes for a melodic sound. PUT expects padding before category.
      if (felucca && userLibraryRecord.size() == end + 2 && i == end + 1)
        for (int step = 0; step < 16; ++step) fm_usb_byte(core,0);
      fm_usb_byte(core,userLibraryRecord[i]);
    }
    fm_usb_byte(core,0xf7);
  }

  void advanceUserSound() {
    if (userSoundJob == UserSoundJob::Idle && legacyUserPresetCursor >= 0) {
      if (!userSoundsReady) {
        requestUserSound(UserSoundJob::Read);
        migratingUserPreset = true;
      } else {
        while (legacyUserPresetCursor < userSoundCapacity &&
               (!userSounds[legacyUserPresetCursor].occupied || userSounds[legacyUserPresetCursor].name.empty()))
          ++legacyUserPresetCursor;
        if (legacyUserPresetCursor == userSoundCapacity) {
          legacyUserPresetCursor = -1;
          legacyUserPresetsPending = false;
        } else {
          const int slot = legacyUserPresetCursor++;
          requestUserSound(UserSoundJob::Export,slot,userSounds[slot].name);
          migratingUserPreset = true;
          userSoundStatus = "Importing presets…";
        }
      }
    }
    if (userSoundJob == UserSoundJob::Idle || userLibraryWrite) return;
    const auto finish = [&](const char* text) {
      if (migratingUserPreset) {
        migratingUserPreset = false;
        if (*text) legacyUserPresetCursor = -1;
      }
      userSoundStatus = text;
      userSoundJob = UserSoundJob::Idle;
      userSoundOpcode = 0;
    };
    if (steady_clock::now() >= userSoundDeadline) {
      finish("No reply. Check bank.");
      userSoundsReady = false;
      return;
    }
    if (!usbAttached) {
      fm_usb(core);
      usbAttached = true;
    }
    if (!fm_usb_ready(core)) return;
    if (!userSoundOpcode) {
      if (userSoundJob == UserSoundJob::Load || userSoundJob == UserSoundJob::Export) {
        userSoundOpcode = userSoundJob == UserSoundJob::Load ? 20 : 17;
        const uint8_t slot = userSoundSlot;
        fm_editor_send(core, userSoundOpcode, &slot, 1);
      } else {
        userSoundOpcode = 16;
        const uint8_t query[] = {uint8_t(userSoundScanned), 16};
        fm_editor_send(core, userSoundOpcode, query, sizeof query);
      }
      return;
    }

    uint8_t reply[512]{};
    const size_t count = fm_editor_reply(core, userSoundOpcode, reply, sizeof reply);
    if (!count) return;
    if (userSoundOpcode == 17) {
      if (reply[0] != userSoundSlot) return;
      if (userSoundJob == UserSoundJob::Import) {
        const size_t parameters = nativeCatalog->fingerprint == 366094792u ? 114 : 126;
        const size_t end = 4 + userSoundNewName.size() + 2 * parameters;
        // Compare the sound, excluding step flags that PUT can normalize.
        if (count >= end && userLibraryRecord.size() >= end &&
            std::equal(reply+1,reply+end,userLibraryRecord.begin()+1)) {
          userSoundOpcode = 20;
          const uint8_t slot = userSoundSlot;
          fm_editor_send(core,userSoundOpcode,&slot,1);
        } else {
          const auto next = std::find_if(userSounds.begin()+userSoundSlot+1,userSounds.end(),[&](const auto& entry) {
            return entry.occupied && entry.name == userSoundNewName;
          });
          if (next == userSounds.end()) {
            importLibrarySound();
          } else {
            userSoundSlot = int(next-userSounds.begin());
            const uint8_t slot = userSoundSlot;
            fm_editor_send(core,userSoundOpcode,&slot,1);
          }
        }
        return;
      }
      userLibraryRecord.assign(reply,reply+count);
      if (recordName(userLibraryRecord) != userSoundNewName) {
        finish(userSoundJob == UserSoundJob::Export ? "Bank changed. Try again." : "Saved locally; export failed");
      } else {
        userLibraryWrite = true;
        userSoundStatus = "Writing sound library…";
      }
      return;
    }
    if (userSoundOpcode == 16) {
      if (count < 3 || reply[0] != userSoundScanned || reply[1] != 16 || reply[2] != userSoundCapacity)
        return;
      size_t cursor = 3;
      for (int index = userSoundScanned; index < userSoundScanned + reply[1]; ++index) {
        if (cursor + 2 >= count) return;
        const bool occupied = reply[cursor] != 0;
        cursor += 2; // Occupancy and native engine index.
        const size_t first = cursor;
        while (cursor < count && reply[cursor]) ++cursor;
        if (cursor == count || cursor - first > 12) return;
        scanSounds[index] = {occupied, std::string(
            reinterpret_cast<const char*>(reply + first),cursor - first)};
        ++cursor;
      }
      userSoundScanned += reply[1];
      if (userSoundScanned < userSoundCapacity) {
        userSoundOpcode = 0;
        return;
      }
      userSounds = scanSounds;
      userSoundsReady = true;
      if (userSoundJob == UserSoundJob::Read) {
        finish("");
      } else if (userSoundJob == UserSoundJob::Import) {
        const auto match = std::find_if(userSounds.begin(),userSounds.end(),[&](const auto& entry) {
          return entry.occupied && entry.name == userSoundNewName;
        });
        if (match == userSounds.end()) {
          importLibrarySound();
        } else {
          userSoundSlot = int(match-userSounds.begin());
          userSoundOpcode = 17;
          const uint8_t slot = userSoundSlot;
          fm_editor_send(core,userSoundOpcode,&slot,1);
        }
      } else if (userSoundJob == UserSoundJob::Replace) {
        const auto& entry = userSounds[userSoundSlot];
        if (!entry.occupied || entry.name != userSoundNewName)
          finish("Bank changed. Try again.");
        else
          storeUserSound();
      } else {
        const auto duplicate = std::find_if(userSounds.begin(),userSounds.end(),[&](const auto& entry) {
          return entry.occupied && string::lowercase(entry.name) == string::lowercase(userSoundNewName);
        });
        const auto empty = std::find_if(userSounds.begin(),userSounds.end(),
            [](const auto& entry) { return !entry.occupied; });
        if (duplicate != userSounds.end() && !userLibraryReplace) {
          finish("Name exists. Use Replace.");
        } else if (empty == userSounds.end()) {
          finish("Bank full. Use Replace.");
        } else {
          userSoundSlot = int(empty-userSounds.begin());
          storeUserSound();
        }
      }
      return;
    }
    if (count < 2 || reply[0] != userSoundSlot) return;
    const bool saving = userSoundOpcode == 19;
    if (reply[1] != 0) {
      finish(saving ? "Save rejected by engine." : "Load rejected by engine.");
      return;
    }
    if (userSoundOpcode == 18) {
      userSounds[userSoundSlot] = {true,userSoundNewName};
      userSoundOpcode = 20;
      const uint8_t slot = userSoundSlot;
      fm_editor_send(core, userSoundOpcode, &slot, 1);
      return;
    }
    selectedUserSound = userSoundSlot;
    userPresetName = userSoundJob == UserSoundJob::Import || userSoundJob == UserSoundJob::Load
        ? userSoundNewName : "";
    selectedNative = -1;
    requestedSlot = -1;
    if (saving) {
      userSounds[userSoundSlot] = {true,userSoundNewName};
      if (userLibrarySave) {
        userSoundOpcode = 17;
        const uint8_t slot = userSoundSlot;
        fm_editor_send(core,userSoundOpcode,&slot,1);
        return;
      }
    }
    finish(saving ? "Saved" : "Loaded");
  }

  bool dreams = false, juno106 = false, nativeMailbox = false;
  int dreamAwait = -1, dreamPoll = 0, dreamBudget = 0;
  bool dreamConfirm = false;
  static const char *hostProfile(const native_browser::Profile *profile) {
    static const std::map<uint32_t, const char *> hosts = {
#include "host_profiles.inc"
    };
    if (!profile) return nullptr;
    const auto it = hosts.find(profile->fingerprint);
    return it == hosts.end() ? nullptr : it->second;
  }
  bool recallMidiSlot(int slot) {
    if (!nativeCatalog) return false;
    if ((dreams || juno106) && !fm_usb_ready(core)) return false;
    if (nativeCatalog->fingerprint == 809506970u) return fm_clatter_kit(core, slot);
    if (dreams && slot >= 0 && slot < 300) {
      fm_dream_scene(core, slot);
      return true;
    }
    if (juno106 && slot >= 0 && slot < 130) {
      fm_juno106_slot(core, slot);
      return true;
    }
    if (!fm_uart_ready(core)) return false;
    const std::string name = nativeCatalog->name;
    if (name == "adrift-0.4.0" && slot >= 1 && slot <= 24) {
      for (int byte : {0xb0, 0, 0, 0xc0, slot-1}) fm_byte(core, byte);
      return true;
    }
    if (name == "sidou-2.0.0" || name == "choppah-1.6") {
      if (name == "sidou-2.0.0") {
        for (int byte : {0xb0, 0, 0, 0xb0, 32, 0}) fm_byte(core, byte);
      }
      fm_byte(core, 0xc0);
      fm_byte(core, slot);
      return true;
    }
    int programOffset = 0;
    int bankSize = 128;
    if (name == "mini-ju08-1.00") programOffset = 8;
    else if (name == "FMini-1 2.6.0") bankSize = 100;
    else if (name != "OberVave 3.5.4" &&
             name != "tekstuur-2.0") return false;
    int absolute = (slot + programOffset) % int(nativeCatalog->stamps.size());
    int bankNumber = absolute / bankSize;
    if (int(nativeCatalog->stamps.size()) > bankSize) {
      for (int byte : {0xb0, 0, bankNumber, 0xb0, 32, bankNumber}) fm_byte(core, byte);
    }
    fm_byte(core, 0xc0);
    fm_byte(core, absolute % bankSize);
    return true;
  }
  const fm_catalog::Bank *catalog = nullptr;
  int requestedSlot = -1, quietSlices = 0;
  // Drive the firmware's own scene shortcut. Count rendered frames between
  // edges so host-block size and emulation speed do not affect debounce.
  int sceneKey = -1, sceneStage = 0, sceneWaitFrames = 0;
  void advanceSceneRecall(int frames) {
    if (!nativeCatalog || frames <= 0) return;
    const bool niagara = nativeCatalog->fingerprint == experimental_browser::Niagara;
    if (!niagara && nativeCatalog->fingerprint != experimental_browser::Monodrone) return;
    sceneWaitFrames -= std::min(frames, sceneWaitFrames);
    if (sceneWaitFrames) return;
    constexpr int whiteKeys[] = {0,2,4,6,7,9,11,12,14,16,18,19,21,23,24,26};
    auto select = [&](bool down) {
      if (rfmWobble) rfmWobble->button(3, down);
      else fm_key(core, 3, down);
    };
    auto white = [&](int index, bool down) {
      const int key = whiteKeys[index];
      if (rfmWobble) {
        const int address = rfmWobble->panel + rfmWobble->layout[1];
        const int mask = 1 << key;
        const int keys = rfmWobble->get(address);
        rfmWobble->set(address, down ? keys | mask : keys & ~mask);
      } else fm_key(core, 14 + key, down);
    };
    if (sceneStage == 0) {
      if (requestedSlot < 0 || requestedSlot >= (niagara ? 64 : 16)) return;
      sceneKey = requestedSlot;
      requestedSlot = -1;
    }
    const int bankKey = sceneKey < 16 ? 14 + sceneKey / 8 : 8 + (sceneKey - 16) / 8;
    if (niagara) {
      switch (sceneStage) {
      case 0: select(true); break;
      case 1: white(bankKey, true); break;
      case 2: white(bankKey, false); break;
      case 3: select(false); break;
      case 4: white(sceneKey % 8, true); break;
      case 5: white(sceneKey % 8, false); break;
      }
      sceneStage = (sceneStage + 1) % 6;
    } else {
      // HOME exits FX key mode. The first white key also latches ROTATE on
      // this release, so approach scene one from two using the PRESETS dial.
      const int key = std::max(sceneKey, 1);
      switch (sceneStage) {
      case 0: fm_key(core, 8, true); break;
      case 1: fm_key(core, 8, false); break;
      case 2: select(true); break;
      case 3: white(key, true); break;
      case 4: white(key, false); break;
      case 5: select(false); break;
      case 6: fm_enc(core, 6, -1); break;
      }
      sceneStage = (sceneStage + 1) % (sceneKey ? 6 : 7);
    }
    if (!sceneStage) {
      selectedNative = sceneKey;
      selectedExperimentalAction = experimental_browser::SceneRecall;
    }
    sceneWaitFrames = 4800;
  }
  std::string bankMessage;
  void advancePreset() {
    if (nativeCatalog && nativeCatalog->fingerprint == experimental_browser::Monodrone) return;
    if (nativeCatalog && nativeCatalog->fingerprint == experimental_browser::Niagara) return;
    if (bubbaRecall >= 0 && fm_bubba_mailbox_idle(core)) {
      const int active = fm_native_factory_slot(core);
      if (active == bubbaRecall) {
        selectedNative = active;
        bubbaRecall = -1;
      } else if (--bubbaReadBudget <= 0) {
        experimentalMessage = "Recall not confirmed";
        bubbaRecall = -1;
      }
    }
    if (dreamAwait >= 0 && fm_usb_ready(core)) {
      int32_t active = -1, pending = -1;
      if (fm_dream_rack_scene(core, &active, &pending)) {
        selectedNative = active;
        if (active == dreamAwait) {
          dreamAwait = -1;
          dreamConfirm = false;
        } else if (pending == dreamAwait) {
          dreamConfirm = true;
        } else if (dreamConfirm) {
          // The native confirmation was cancelled.
          dreamAwait = -1;
          dreamConfirm = false;
        }
      }
      if (dreamAwait >= 0 && --dreamPoll <= 0) {
        fm_dream_rack_query(core);
        dreamPoll = 2048;
      }
      if (dreamAwait >= 0 && !dreamConfirm && --dreamBudget <= 0)
        dreamAwait = -1;
    }
    if (requestedSlot < 0 || --quietSlices > 0)
      return;
    quietSlices = 128;
    if (bubbaLoaded && !fm_bubba_panel_ready(core))
      return;
    bool sent = catalog || nativeMailbox
      ? fm_factory_slot(core, static_cast<uint32_t>(requestedSlot))
      : recallMidiSlot(requestedSlot);
    if (sent) {
      invalidateMotionTarget();
      if (dreams) {
        dreamAwait = requestedSlot;
        dreamPoll = 128;
        dreamBudget = 240000;
        dreamConfirm = false;
      } else if (bubbaLoaded) {
        bubbaRecall = requestedSlot;
        // A stopped audio core can take millions of emulated frames
        // to apply the factory change after accepting the mailbox.
        bubbaReadBudget = 120000;
        experimentalMessage = "";
      } else if (nativeCatalog) {
        selectedNative = requestedSlot;
      }
      requestedSlot = -1;
    }
  }
  static std::vector<uint8_t> readBytes(const std::string &path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f || f.tellg() <= 0 || f.tellg() > 32 * 1024 * 1024)
      return {};
    std::vector<uint8_t> data(static_cast<size_t>(f.tellg()));
    f.seekg(0);
    if (!f.read(reinterpret_cast<char *>(data.data()), data.size()))
      return {};
    return data;
  }
  static uint32_t firmwareHash(const std::vector<uint8_t>& bytes) {
    uint32_t h = 2166136261u;
    for (auto byte : bytes) h = (h ^ byte) * 16777619u;
    return h;
  }
  bool addBundledHostEngine() {
    if (!pluginInstance || !system::isFile(asset::plugin(pluginInstance, choralHostAsset)))
      return false;
    std::lock_guard<std::mutex> lock(guard);
    bank.try_emplace(choralHostName);
    return true;
  }
  void importBank(std::string dir) {
    if (!system::isDirectory(dir)) {
      addBundledHostEngine();
      return;
    }
    const bool factory = pluginInstance && dir == asset::plugin(pluginInstance, "Firmwares");
    unsigned count = 0;
    for (auto &path : system::getEntries(dir)) {
      if (string::lowercase(system::getExtension(path)) != ".fwsc")
        continue;
      auto bytes = readBytes(path);
      if (bytes.empty())
        continue;
      auto key = system::getStem(path);
      std::lock_guard<std::mutex> lock(guard);
      if (bank.count(key) && bank.at(key).bytes != bytes) {
        std::string base = key;
        for (int i = 2; bank.count(key) && bank.at(key).bytes != bytes; ++i)
          key = base + " (" + std::to_string(i) + ")";
      }
      if (!bank.count(key)) {
        auto& entry = bank[key];
        entry.contentHash = firmwareHash(bytes);
        entry.profile = native_browser::identify(bytes);
        entry.bytes = std::move(bytes);
      }
      if (factory && key == system::getStem(path)) bank.at(key).factoryBrowserEntry = true;
      ++count;
    }
    count += addBundledHostEngine();
    std::lock_guard<std::mutex> lock(guard);
    directory = dir;
    bankMessage = count ? "" : "No readable firmware files";
  }
  void chooseBank() {
    char *path = osdialog_file(OSDIALOG_OPEN_DIR, nullptr, nullptr, nullptr);
    if (path) {
      std::string dir(path);
      std::free(path);
      importBank(dir);
    }
  }
  static const char* hostBuildFor(const std::string &key, const BankEntry &entry) {
    if (key == choralHostName && entry.bytes.empty() && entry.flash.empty())
      return choralHostName;
    if (key == "after-images-3.1") {
      const auto* profile = entry.profile;
      return profile && profile->fingerprint == 1958800293u ? afterHostName : nullptr;
    }
    if (!entry.flash.empty()) return nullptr;
    for (const auto& candidate : expansionHosts)
      if (key == candidate.key && entry.contentHash == candidate.contentHash)
        return candidate.label;
    if (key == "baile-0.3" && entry.contentHash == 3364944073u) return "baile-0.3 Host Audition";
    if (key == "dungeon-tracker-1.5" && entry.contentHash == 4024329978u) return "dungeon-tracker-1.5 Host Audition";
    if (key == "fmlarynx-0.4.2" && entry.contentHash == 1452045643u) return "fmlarynx-0.4.2 Host Audition";
    if (key == "freitakt-1.0.1" && entry.contentHash == 2661990673u) return "freitakt-1.0.1 Host Audition";
    if (key == "gabberkix-1.1.0" && entry.contentHash == 1496844291u) return "gabberkix-1.1.0 Host Audition";
    if (key == "GR!MM 2.0.2" && entry.contentHash == 1721524779u) return "GR!MM 2.0.2 Host Audition";
    if (key == "hortator-1.0.1" && entry.contentHash == 3153376547u) return "hortator-1.0.1 Host Audition";
    if (key == "Melodee 1.6.1" && entry.contentHash == 1407238488u) return "Melodee Host Audition";
    if (key == "Mutable Dreams 2.4" && entry.contentHash == 158820944u) return "Mutable Dreams Host Audition";
    if (key == "omni-0.5" && entry.contentHash == 1566996427u) return "omni-0.5 Host Audition";
    if (key == "tekstuur-2.0" && entry.contentHash == 139208360u) return "tekstuur-2.0 Host Audition";
    if (key == "X0X 1.3" && entry.contentHash == 1564841732u) return "X0X 1.3 Host Audition";
    if (key == "AMB-1 1.3.2" && entry.profile && entry.profile->fingerprint == 3895436371u)
      return ambHostName;
    if (key == "polly-0.6.4" && entry.profile && entry.profile->fingerprint == 2823635811u)
      return pollyHostName;
    if (key == "GHOULBOX 2.4" && entry.profile && entry.profile->fingerprint == experimental_browser::Ghoul)
      return ghoulHostName;
    if (key == "sidou-2.0.0" && entry.profile && entry.profile->fingerprint == 3010576927u)
      return sidouHostName;
    if (key == "fm-kick-0.5.1" && entry.profile && entry.profile->fingerprint == 1916531135u)
      return kickHostName;
    if (key == "FMini-1 2.6.0" || key == "Clipper 1.3.1" || key == "SLOOP 2.8.5") {
      const auto* profile = entry.profile;
      if (!profile) return nullptr;
      if (key == "FMini-1 2.6.0" && profile->fingerprint == 3600234999u) return "FMini-1 Host Audition";
      if (key == "Clipper 1.3.1" && profile->fingerprint == 2339798705u) return clipperHostName;
      if (key == "SLOOP 2.8.5" && profile->fingerprint == 2817146901u)
        return "SLOOP 2.8.5 Host Audition";
    }
    return nullptr;
  }
  bool hasHostPresetCatalog() const {
    return rfmWobble && (name == "FMini-1 Host Audition" || name == clipperHostName ||
        name == kickHostName || name == sidouHostName || isAppHost(name));
  }
  // Caller holds guard. Preserve imported sounds and bank edits before leaving this engine.
  bool rememberActiveEngine() {
    auto previous = bankKey;
    if (previous.empty() && core)
      for (const auto &entry : bank)
        if (entry.second.bytes == package) {
          previous = entry.first;
          break;
        }
    if (!previous.empty() && (core || rfmWobble)) {
      auto& entry = bank[previous];
      if (storesHostFlash()) {
        try {
          entry.hostFlash = rfmWobble->snapshotFlash();
          if (isAppHost(name))
            selectedNative = rfmWobble->call("rfm1_efm_current", {}, true);
        } catch (const std::exception& error) {
          WARN("Could not save host engine state: %s", error.what());
          bankMessage = "Could not save: " + previous;
          return false;
        }
        entry.flash.clear();
      } else {
        const uint8_t *data = nullptr;
        const auto count = fm_snapshot(core, &data);
        if (count)
          entry.flash.assign(data, data + count);
        else
          entry.flash.clear();
        entry.hostFlash.clear();
      }
      entry.hostPreset = name == sidouHostName || name == ghoulHostName || isAppHost(name) ? selectedNative : -1;
      entry.midiChannel = channel.load();
      entry.userPresetsReady = hasUserSoundBank() && !legacyUserPresetsPending;
    }
    return true;
  }
  bool switchEngine(const std::string &key) {
    BankEntry target;
    {
      std::lock_guard<std::mutex> lock(guard);
      auto it = bank.find(key);
      if (it == bank.end())
        return false;
      if (firmwareLoaded && package == it->second.bytes) {
        bankKey = key;
        return true;
      }
      target = it->second;
      if (!rememberActiveEngine()) return false;
    }
    const auto* hostBuild = hostBuildFor(key, target);
    const auto label = hostBuild ? std::string(hostBuild) : key;
    if (!load(label, std::move(target.bytes), target.flash, !target.userPresetsReady, target.hostFlash)) {
      std::lock_guard<std::mutex> lock(guard);
      bankMessage = "Rejected: " + key;
      return false;
    }
    std::lock_guard<std::mutex> lock(guard);
    bankKey = key;
    if (isAppHost(label) && target.hostPreset >= 0)
      requestedSlot = target.hostPreset;
    if (label == sidouHostName && target.hostPreset >= 0 && target.hostPreset < 4)
      requestedSlot = target.hostPreset;
    if (label == ghoulHostName && target.hostPreset >= 0) {
      selectedNative = target.hostPreset;
      selectedExperimentalAction = experimental_browser::Sound;
    }
    channel = target.midiChannel >= 0 ? target.midiChannel
                                      : (key.compare(0, 3, "X0X") == 0 ? 9 : 0);
    bankMessage.clear();
    return true;
  }

  std::atomic<int> routes[4];
  std::atomic<unsigned> monoOutputPairs{0};
  std::atomic<bool> foldUnpatchedB{true};

  void splitEngineOutputs() {
    auto* b = ensureSecondSlot();
    foldUnpatchedB = false;
    routes[0] = 1;
    routes[1] = 0;
    b->routes[0] = 0;
    b->routes[1] = 1;
    monoOutputPairs.fetch_and(~3u);
  }
  std::array<std::atomic<int>, OUTPUTS> monoRoutes;
  std::array<std::atomic<float>, OUTPUTS> stereoInputPan;
  std::array<float, OUTPUTS> stereoRightGain{};
  std::atomic<bool> recallStereoPan{true};
  static float defaultStereoInputPan(int input) { return input % 2 ? 1.f : -1.f; }
  void setStereoInputPan(int input, float value) {
    if (std::isfinite(value)) stereoInputPan[input].store(clamp(value,-1.f,1.f),std::memory_order_relaxed);
  }
  void setOutputMode(int jack, bool mono) {
    const unsigned bit = 1u << (jack / 2);
    if (mono) monoOutputPairs.fetch_or(bit);
    else monoOutputPairs.fetch_and(~bit);
  }
  bool outputIsMono(int jack) const { return monoOutputPairs.load() & (1u << (jack / 2)); }
  int outputRoute(int jack, unsigned modes) const {
    const int route = monoRoutes[jack].load(std::memory_order_relaxed);
    return (modes & (1u << (jack / 2))) && route >= 0
        ? route : routes[jack / 2].load(std::memory_order_relaxed);
  }
  std::atomic<int> keys[5];
  static const char *nativeAction(int key) {
    static const char *labels[] = {
      "Octave down", "Octave up", "FX", "Scale / Select", "Envelope", "LFO", "Edit",
      "Global", "Home", "Save", "Arpeggiator", "Sequencer", "Play", "Record"
    };
    return labels[key];
  }
  engine_shortcuts::Action shortcut(int button) const {
    const int custom = keys[button].load();
    if (custom >= 0) return {custom, nativeAction(custom)};
    if (button == 2 && acceptsBaudBank()) {
      if (baudFxView) return {3, "Open Effect"};
      if (baudFxDetail) return {8, "Back to Effects"};
    }
    const auto &profile = shortcutProfile ? *shortcutProfile : engine_shortcuts::fallback;
    return profile[button - 2];
  }
  void applyShortcut(int button, bool down) {
    if (down && effectsHeld) {
      fm_key(core, effectAccess.key, false);
      effectsHeld = false;
    }
    const auto index = button - 2;
    auto &active = shortcutDown[index];
    auto &tap = shortcutTapSlices[index];
    if (down) {
      if (active >= 0 || picking) return;
      const bool baudDefault = keys[button] < 0 && acceptsBaudBank();
      int key = shortcut(button).key;
      if (button == 2 && baudDefault) {
        key = fm_baud_fx_view(core) ? 3 : fm_baud_fx_detail(core) ? 8 : 2;
      }
      if (key >= engine_shortcuts::Browser) {
        shortcutPage = key;
        return;
      }
      active = key;
      shortcutMinimumSlices[index] = std::max(1, clockMHz.load() * 128 / 240);
      shortcutReleased[index] = false;
      // Baud Girl defaults are navigation taps. Its hold behavior is available
      // through Controls and explicit native mappings.
      if (baudDefault) tap = std::max(1, clockMHz.load() * 128 / 240);
      fm_key(core, active, true);
    } else if (active >= 0 && !tap) {
      if (shortcutMinimumSlices[index] > 0) {
        shortcutReleased[index] = true;
      } else {
        fm_key(core, active, false);
        active = -1;
      }
    }
  }
  void advanceShortcuts() {
    for (size_t i = 0; i < shortcutTapSlices.size(); ++i) {
      auto &tap = shortcutTapSlices[i];
      auto &minimum = shortcutMinimumSlices[i];
      if (minimum > 0) --minimum;
      if ((tap > 0 && --tap == 0) || (minimum == 0 && shortcutReleased[i])) {
        fm_key(core, shortcutDown[i], false);
        shortcutDown[i] = -1;
        shortcutReleased[i] = false;
      }
    }
  }
  bool requestFeluccaValue(uint8_t track, uint8_t knob, int percent) {
    if (!core || !track || knob >= 4 || percent < 0 || percent > 100 ||
        feluccaValue.track || fm_felucca_fx_view(core) != track)
      return false;
    fm_felucca_fx_cancel(core);
    feluccaValue.track = track;
    feluccaValue.knob = knob;
    feluccaValue.raw = (percent * 127 + 50) / 100;
    feluccaValue.slices = 36000;
    feluccaNotice = "";
    return true;
  }
  void advanceFeluccaValue() {
    auto &edit = feluccaValue;
    if (!edit.track) return;
    if (--edit.slices == 0) {
      feluccaNotice = "Felucca did not confirm the value";
      edit = {};
      return;
    }
    // ED_TRACK_PARAM addresses this track directly without selecting it.
    uint8_t msg[]{uint8_t(edit.track - 1), uint8_t(33 + edit.knob), edit.raw, 64};
    if (edit.sent) {
      uint8_t reply[4]{};
      if (fm_editor_reply(core, 31, reply, sizeof reply) == sizeof reply &&
          reply[0] == msg[0] && reply[1] == msg[1]) {
        if (!std::equal(reply, reply + sizeof reply, msg))
          feluccaNotice = "Felucca returned a different value";
        edit = {};
      }
      return;
    }
    if (fm_felucca_fx_view(core) != edit.track) {
      edit = {};
      return;
    }
    if (!usbAttached) {
      fm_usb(core);
      usbAttached = true;
    }
    if (!fm_usb_ready(core)) return;
    fm_editor_send(core, 31, msg, sizeof msg);
    edit.sent = true;
  }
  void advanceEffects() {
    if (effectsSlices > 0) {
      if (--effectsSlices == 0) fm_key(core, effectsKey, false);
      return;
    }
    if (effectsEditorWait > 0) {
      --effectsEditorWait;
      if (fm_choral_fx_state(core) != 1) return;
      effectsEditorWait = 0;
      effectsRequested = true;
    }
    if (!effectsRequested) return;
    effectsRequested = false;
    if (effectAccess.mode == native_effects::Unavailable) return;
    if (effectAccess.mode == native_effects::Hold) {
      effectsHeld = !effectsHeld;
      fm_key(core, effectAccess.key, effectsHeld);
      return;
    }
    if (std::find(shortcutDown.begin(), shortcutDown.end(), effectAccess.key) != shortcutDown.end())
      return;
    effectsKey = effectAccess.key;
    if (effectAccess.mode == native_effects::ChoralEditor) {
      const int editor = fm_choral_fx_state(core);
      if (editor < 0) return;
      if (editor == 0) {
        effectsKey = 6;
        effectsEditorWait = clockMHz.load() * 25;
      }
    }
    if (acceptsBaudBank() && fm_baud_fx_view(core)) return;
    if (acceptsBaudBank() && fm_baud_fx_detail(core)) effectsKey = 8;
    effectsSlices = std::max(1, clockMHz.load() * 128 / 240);
    fm_key(core, effectsKey, true);
  }
  explicit FM1(bool nested = false) : nestedEngine(nested) {
    config(PARAMS, INPUTS, OUTPUTS, 0);
    for (int jack=0; jack<OUTPUTS; ++jack) {
      monoRoutes[jack] = -1;
      setStereoInputPan(jack,defaultStereoInputPan(jack));
    }
    const int defaults[] = {8, 2, -1, -1, -1};
    for (int i = 0; i < 5; i++) {
      const float infinity = std::numeric_limits<float>::infinity();
      configParam<EncoderQuantity>(i, -infinity, infinity, 0,
                                   "Encoder " + std::to_string(i + 1))
          ->snapEnabled = true;
      configButton(BUTTON + i,
                   i ? std::string("Button ") + char('A' + i - 1) : "Home");
      keys[i] = defaults[i];
    }
    for (int i = 0; i < 4; i++) {
      laneSlots[i] = i == 1 ? 2 : 1;
      configInput(CV + i, "Modulation input " + std::to_string(i + 1));
      configInput(GATE + i, "Modulation input " + std::to_string(i + 5));
      routes[i] = i == 0 ? 1 : 0;
      for (int s = 0; s < 2; s++)
        configOutput(i * 2 + s, "Audio output " + std::to_string(i * 2 + s + 1));
    }
    for (int slot = 0; slot < 2; ++slot) {
      const std::string label = slot == 0 ? "Slot A " : "Slot B ";
      configParam(mixParam(slot, LEVEL), 0, 1.5f, 1, label + "level", "%", 0, 100);
      configParam(mixParam(slot, PAN), -1, 1, 0, label + "pan", "%", 0, 100);
      configSwitch(mixParam(slot, MUTE), 0, 1, 0, label + "mute", {"Off", "On"});
    }
    configParam(CROSSFADE, -1, 1, 0, "A/B crossfade", "%", 0, 100);
    getParamQuantity(4)->description = setupTooltip;
    configInput(CLOCK, "MIDI clock pulse (24 PPQN)");
    configInput(RESET, "MIDI restart");
    configInput(AUDIO, "Stereo input");
    worker = std::thread([this] { run(); });
  }
  ~FM1() {
    stop = true;
    worker.join();
    if (core)
      fm_free(core);
  }
  using CorePtr = std::unique_ptr<FirmwareMachine, decltype(&fm_free)>;

  static CorePtr openCore(const std::vector<uint8_t>& bytes,
                          const std::vector<uint8_t>& saved, int mhz) {
    const auto* bank = fm_catalog::identify(bytes);
    const char* host = bank ? bank->hostFile : hostProfile(native_browser::identify(bytes));
    const auto runtime = host && pluginInstance
        ? readBytes(asset::plugin(pluginInstance, std::string("res/host/") + host))
        : std::vector<uint8_t>{};
    const auto& source = host ? runtime : bytes;
    return CorePtr(source.empty() ? nullptr :
        fm_open(source.data(), source.size(), saved.data(), saved.size(), mhz), fm_free);
  }

  bool storesHostFlash() const {
    return rfmWobble && (name == "baile-0.3 Host Audition" ||
        name == "dungeon-tracker-1.5 Host Audition" ||
        name == "fmlarynx-0.4.2 Host Audition" ||
        name == "freitakt-1.0.1 Host Audition" ||
        name == "gabberkix-1.1.0 Host Audition" ||
        name == "GR!MM 2.0.2 Host Audition" ||
        name == "hortator-1.0.1 Host Audition" ||
        name == "Melodee Host Audition" ||
        name == "Mutable Dreams Host Audition" ||
        name == "omni-0.5 Host Audition" ||
        name == "tekstuur-2.0 Host Audition" ||
        name == "X0X 1.3 Host Audition" || name == "SLOOP 2.8.5 Host Audition" || name == clipperHostName || name == afterHostName || name == choralHostName ||
        name == kickHostName || name == sidouHostName || name == ghoulHostName || isAppHost(name) ||
        expansionHostNamed(name));
  }

  bool load(const std::string& label, std::vector<uint8_t> bytes,
            const std::vector<uint8_t>& saved = {}, bool migrate = true,
            const std::vector<uint8_t>& hostFlash = {}) {
    auto opened = openCore(bytes, saved, clockMHz.load());
    return installCore(label, std::move(bytes), std::move(opened), migrate && !saved.empty(), saved, hostFlash);
  }

  static std::unique_ptr<RfmPlayer> openChoralHost(const std::vector<uint8_t>& hostFlash) {
    if (!pluginInstance)
      throw std::runtime_error("ChoralRoot host is unavailable");
    auto player = std::make_unique<RfmPlayer>();
    player->boot(asset::plugin(pluginInstance, choralHostAsset), false, {}, false, hostFlash);
    return player;
  }

  bool installCore(const std::string& label, std::vector<uint8_t> bytes, CorePtr next, bool migrate = false, const std::vector<uint8_t>& saved = {},
                   const std::vector<uint8_t>& hostFlash = {}, std::unique_ptr<RfmPlayer> preparedHost = {}) {
    auto hostWobble = std::move(preparedHost);
    const bool choral = label == choralHostName && bytes.empty() && saved.empty();
    if (choral && !hostWobble) {
      try {
        hostWobble = openChoralHost(hostFlash);
      } catch (const std::exception& error) {
        WARN("ChoralRoot host: %s", error.what());
        return false;
      }
    }
    const bool hostAfter = label == rfmAfterName || label == rfmAfterSavedName || label == afterHostName;
    const HostCandidate* candidate=nullptr;
    for (const auto& v : hostCandidates)
      if (label==v.label) candidate=&v;
    const auto* expansion = expansionHostNamed(label);
    if (expansion && firmwareHash(bytes) != expansion->contentHash) {
      WARN("Rejected host firmware revision: %s", label.c_str());
      return false;
    }
    if (label == rfmWobbleName || hostAfter || candidate || expansion) {
      try {
        hostWobble = std::make_unique<RfmPlayer>();
        const std::string path = expansion ? "res/" + std::string(expansion->file) :
          candidate ? "res/" + std::string(candidate->host) :
          hostAfter ? "res/after-images-3.1.rfm1" : "res/clipper-1.3.1.rfm1";
        hostWobble->boot(asset::plugin(pluginInstance,path),hostAfter,
                         label==rfmAfterSavedName || label==afterHostName ? saved : std::vector<uint8_t>{},
                         label==rfmWobbleName, hostFlash, label==rfmAfterName || label==rfmAfterSavedName);
      } catch (const std::exception& error) {
        WARN("Wobble host audition: %s", error.what());
        return false;
      }
    }
    const auto* factoryBank = hostWobble ? nullptr : fm_catalog::identify(bytes);
    const bool niagaraHost = expansion && !std::strcmp(expansion->key, "niagara-0.3.1");
    const auto* nativeProfile = !niagaraHost && hostWobble && label != "FMini-1 Host Audition" && label != clipperHostName && label != afterHostName && label != kickHostName &&
        label != sidouHostName && label != ghoulHostName && !isAppHost(label)
        ? nullptr : native_browser::identify(bytes);
    const char* host = factoryBank ? factoryBank->hostFile : hostProfile(nativeProfile);
    std::lock_guard<std::mutex> lock(guard);
    if (!next && !((choral || expansion) && hostWobble)) {
      if (!firmwareLoaded)
        status = "Package rejected";
      WARN("Rejected FM-1 package: %s", label.c_str());
      return false;
    }
    name = label;
    std::string engineName = string::lowercase(system::getFilename(label));
    localPresetCatalog = isCatalogShrub(bytes);
    shrub = localPresetCatalog.load() || engineName == "shrub" || engineName == "shrub.fwsc";
    catalog = factoryBank;
    nativeCatalog = nativeProfile;
    const uint32_t fingerprint = shrub ? shrubFingerprint :
                                 factoryBank ? factoryBank->fingerprint :
                                 nativeProfile ? nativeProfile->fingerprint : 0;
    shortcutProfile = engine_shortcuts::find(fingerprint);
    constexpr uint32_t prismFingerprint=0x057ca196u;
    nativeAudioInput = fingerprint == 1335198298u ||
        fingerprint == experimental_browser::April || fingerprint == prismFingerprint;
    bubbaLoaded = fingerprint == 2962478199u;
    // These engines listen for MIDI on the native USB device.
    usbMidiInput = (bytes.size() == 610280 && firmwareHash(bytes) == 0xe84259b6u) || fingerprint == 3364944073u || fingerprint == 2962478199u ||
                   fingerprint == 426774071u;
    effectAccess = native_effects::access(shortcutProfile ? fingerprint : 0);
    sloopLoaded = nativeCatalog && nativeCatalog->fingerprint == experimental_browser::Sloop;
    nativeMailbox = host && nativeProfile;
    juno106 = nativeCatalog && nativeCatalog->fingerprint == 1038692685u;
    dreams = nativeCatalog && nativeCatalog->fingerprint == 158820944u;
    bankKey.clear();
    package = std::move(bytes);
    replaceCore(next.release());
    rfmWobble = std::move(hostWobble);
    expansionRuntime = expansion != nullptr;
    hostPresetNavigation.store(candidate != nullptr || expansion != nullptr || choral, std::memory_order_relaxed);
    if (rfmWobble) rfmWobble->display(lcd.data());
    if (migrate && hasUserSoundBank()) {
      legacyUserPresetsPending = true;
      legacyUserPresetCursor = 0;
    }
    firmwareLoaded = true;
    return true;
  }
  // The caller holds guard.
  void replaceCore(FirmwareMachine *next) {
    rfmWobble.reset();
    hostPresetNavigation.store(false,std::memory_order_relaxed);
    expansionRuntime = false;
    invalidateMotionTarget();
    for (auto &track : motionTracks) track.timeline = {};
    if (core)
      fm_free(core);
    core = next;
    usbAttached = false;
    audioInput.clear();
    sloopBrowserChannel = -2;
    bubbaChannel = -1;
    bubbaRecall = -1;
    baudFxView = 0;
    aprilHomeView = -1;
    feluccaFxView = 0;
    feluccaValue = {};
    feluccaNotice = "";
    baudFxDetail = false;
    shortcutDown.fill(-1);
    shortcutTapSlices.fill(0);
    shortcutMinimumSlices.fill(0);
    shortcutReleased.fill(false);
    shortcutPage = 0;
    effectsRequested = effectsHeld = false;
    effectsEditorWait = 0;
    effectsKey = -1;
    effectsSlices = 0;
    selectedNative = selectedUserSound = -1;
    userSoundJob = UserSoundJob::Idle;
    userSoundOpcode = 0;
    userSoundSlot = -1;
    userSoundScanned = 0;
    userSoundsReady = false;
    userLibraryWrite = false;
    legacyUserPresetsPending = migratingUserPreset = false;
    legacyUserPresetCursor = -1;
    userSounds = {};
    userSoundStatus.clear();
    userPresetName.clear();
    dreamAwait = -1;
    dreamConfirm = false;
    selectedExperimentalAction = 0;
    experimentalSelection = {};
    experimentalCommand = {};
    experimentalMessage = "";
    padNote = -1;
    sceneStage = 0;
    // Let the touch scanner calibrate after boot before a patch-restored recall.
    sceneWaitFrames = 96000;
    longPanelKeys = 0; panelKeys = 0;
    requestedSlot = -1;
    program = -1;
    lastShrubProgram = -1;
    status = "Running";
    ++generation;
  }
  bool clearEngine(bool remember = false) {
    std::lock_guard<std::mutex> lock(guard);
    if (remember && !rememberActiveEngine()) return false;
    firmwareLoaded = false;
    replaceCore(nullptr);
    name.clear();
    std::vector<uint8_t>().swap(package);
    bankKey.clear();
    nativeCatalog = nullptr;
    catalog = nullptr;
    shortcutProfile = nullptr;
    shrub = localPresetCatalog = false;
    nativeAudioInput = sloopLoaded = bubbaLoaded = usbMidiInput = false;
    nativeMailbox = juno106 = dreams = false;
    effectAccess = {};
    status = "No firmware loaded";
    picking = false;
    events.clear();
    return true;
  }
  bool acceptsBaudBank() const {
    return core && nativeCatalog && nativeCatalog->fingerprint == experimental_browser::Baud;
  }
  int importBaudBank(const std::vector<uint8_t> &presets) {
    std::lock_guard<std::mutex> lock(guard);
    if (!acceptsBaudBank()) return -1;
    const uint8_t *saved = nullptr;
    const size_t size = fm_snapshot(core, &saved);
    auto *next = fm_open(package.data(), package.size(), saved, size, clockMHz.load());
    if (!next) return -1;
    const int imported = fm_baud_import_bank(next, presets.data(), presets.size());
    if (imported > 0)
      replaceCore(next);
    else
      fm_free(next);
    return imported;
  }
  void chooseBaudBank() {
    auto *filters = osdialog_filters_parse("Baud Girl preset bank:syx");
    char *raw = osdialog_file(OSDIALOG_OPEN, nullptr, nullptr, filters);
    osdialog_filters_free(filters);
    if (!raw) return;
    std::string path(raw);
    std::free(raw);
    auto presets = readBytes(path);
    if (!osdialog_message(OSDIALOG_WARNING, OSDIALOG_OK_CANCEL,
        "Import this 128-preset bank into Baud Girl? The import fills untouched starter slots and keeps saved edits. The firmware restarts. Save any edits you want to keep before importing.")) return;
    const int imported = importBaudBank(presets);
    if (imported < 0) {
      osdialog_message(OSDIALOG_ERROR, OSDIALOG_OK,
          "Choose a complete Baud Girl Device Manager preset bank (.syx) with all 128 slots.");
      return;
    }
    const auto result = std::to_string(imported) + " of 128 slots updated. Save the Rack patch to keep the imported bank.";
    osdialog_message(OSDIALOG_INFO, OSDIALOG_OK, result.c_str());
  }
  void openFile() {
    char *raw = osdialog_file(OSDIALOG_OPEN, nullptr, nullptr, nullptr);
    if (!raw)
      return;
    std::string path(raw);
    std::free(raw);
    readPath(path);
  }
  void readPath(const std::string &path) {
    importBank(system::getDirectory(path));
    auto bytes = readBytes(path);
    std::string key;
    {
      std::lock_guard<std::mutex> lock(guard);
      for (const auto &it : bank)
        if (it.second.bytes == bytes) {
          key = it.first;
          break;
        }
    }
    if (!key.empty())
      switchEngine(key);
    else if (!bytes.empty())
      load(system::getFilename(path), std::move(bytes));
  }
  struct MotionTrack {
    knob_motion::Timeline timeline;
    knob_motion::Cursor cursor;
    uint64_t context = 0;
    int displayAnchor = 0;
    std::atomic<int> displayOffset{0};
  };
  std::array<MotionTrack, 4> motionTracks;
  uint64_t motionContext = 1;
  std::atomic<unsigned> playingMotion{0};
  int motionSamples = 0;

  void invalidateMotionTarget() {
    ++motionContext;
    playingMotion = 0;
    motionSamples = 0;
    for (auto &track : motionTracks)
      track.displayOffset = 0;
  }
  uint64_t beginMotionTake(unsigned knob, bool *wasPlaying = nullptr) {
    std::lock_guard<std::mutex> lock(guard);
    if (!core || status != "Running" || picking) return 0;
    if (wasPlaying) *wasPlaying = (playingMotion & (1u << knob)) != 0;
    playingMotion &= ~(1u << knob);
    return motionContext;
  }
  void resumeAbortedTake(unsigned knob, uint64_t context) {
    std::lock_guard<std::mutex> lock(guard);
    if (motionContext == context && motionTracks[knob].context == context)
      playingMotion |= 1u << knob;
  }
  void replaceMotionTake(unsigned knob, uint64_t context, knob_motion::Timeline take) {
    std::lock_guard<std::mutex> lock(guard);
    if (motionContext != context || !take.valid()) return;
    auto &track = motionTracks[knob];
    track.timeline = std::move(take);
    track.cursor.begin(track.timeline);
    track.context = context;
    track.displayAnchor = track.displayOffset.load(std::memory_order_relaxed);
    playingMotion |= 1u << knob;
  }
  void pauseMotion(unsigned knob) {
    playingMotion.fetch_and(~(1u << knob),std::memory_order_relaxed);
  }
  void toggleMotion(unsigned knob) {
    std::lock_guard<std::mutex> lock(guard);
    const auto &track = motionTracks[knob];
    if (track.context == motionContext && !track.timeline.points.empty())
      playingMotion ^= 1u << knob;
  }
  void clearMotion(unsigned knob) {
    std::lock_guard<std::mutex> lock(guard);
    auto &track = motionTracks[knob];
    playingMotion &= ~(1u << knob);
    track.context = 0;
    track.timeline = {};
  }
  void advanceMotion(int frames) {
    if (!playingMotion || frames <= 0) return;
    motionSamples += frames;
    if (motionSamples < 44) return;
    const double elapsed = motionSamples / 44.1;
    motionSamples = 0;
    for (unsigned i=0; i<motionTracks.size(); ++i) if (playingMotion & (1u << i)) {
      auto &track = motionTracks[i];
      track.cursor.advance(track.timeline,elapsed,[&](int detents) {
        fm_enc(core,panelEncoders[i],detents);
        return true;
      });
      track.displayOffset.store(track.displayAnchor + track.cursor.position - track.timeline.endpoint,
                                std::memory_order_relaxed);
    }
  }

  void applyEvent(const Event &event) {
    if ((event.type == 2 || event.type == 3) ||
        (event.type == 1 && (event.id == 0 || event.id == 1 || event.id == 6)) ||
        (event.type == 0 && ((event.id & 0xf0) == 0xc0 || event.id == 0xf0)))
      invalidateMotionTarget();

    if ((event.type == 2 || event.type == 3) && event.value) effectsEditorWait = 0;
    if ((event.type == 1 && (event.id == 6 || event.id == 1)) ||
        (event.type == 0 && (event.id & 0xf0) == 0xc0))
      selectedUserSound = -1;
    switch (event.type) {
    case 0: (usbMidiInput ? fm_usb_byte : fm_byte)(core, event.id); break;
    case 1: fm_enc(core, event.id, event.value); break;
    case 2: fm_key(core, event.id, event.value != 0); break;
    case 3: applyShortcut(event.id, event.value != 0); break;
    }
  }
  void advanceGhoulHostSelection() {
    if (experimentalSelection.type != experimental_browser::Sound)
      return;
    const int id = experimentalSelection.id;
    const auto finish = [&](const char* message) {
      if (!*message) {
        selectedNative = id;
        selectedExperimentalAction = experimental_browser::Sound;
      }
      experimentalMessage = message;
      experimentalSelection = {};
      experimentalCommand = {};
    };
    if (--experimentalWait <= 0) {
      finish("Firmware did not confirm");
      return;
    }
    if (!experimentalCommand.opcode) {
      experimentalCommand = experimental_browser::command(experimental_browser::Ghoul,
          experimental_browser::Sound, id);
      if (!rfmWobble->sendPresetCommand(experimentalCommand.data[0], experimentalCommand.data[1]))
        finish("MIDI queue busy");
      // One RFM1 block takes about 3 ms, unlike an emulator slice.
      experimentalWait = 300;
      return;
    }
    const auto reply = rfmWobble->readPresetReply();
    if (reply[0] >= 0)
      finish(reply[0] == experimentalCommand.data[0] && reply[1] == experimentalCommand.data[1]
          ? "" : "Select a synth track");
  }
  void run() {
    auto viewAt = steady_clock::now();
    while (!stop) {
      bool idle = true;
      {
        std::lock_guard<std::mutex> lock(guard);
        if (rfmWobble && status == "Running" && audio.size() < 1024) {
          idle = false;
          try {
            while (!events.empty()) {
              const auto change = events.shift();
              if (change.type == 0) rfmWobble->midiByte(uint8_t(change.id));
              if (!rfmWobble->wobblePreset && change.type == 2)
                rfmWobble->button(change.id,change.value!=0);
              if ((name == ghoulHostName || name == sidouHostName || name == kickHostName || isAppHost(name) || expansionRuntime) && change.type == 3) {
                auto& pressed = shortcutDown[change.id - 2];
                if (change.value && pressed < 0 && !picking) {
                  const int key = shortcut(change.id).key;
                  if (key >= engine_shortcuts::Browser) shortcutPage = key;
                  else {
                    pressed = key;
                    rfmWobble->button(pressed, true);
                  }
                } else if (!change.value && pressed >= 0) {
                  rfmWobble->button(pressed, false);
                  pressed = -1;
                }
              }
              if (rfmWobble->afterImages && change.type == 3 && change.id == 2)
                rfmWobble->button(6,change.value!=0);
              if (change.type == 1 && change.id >= 2 && change.id <= 5)
                rfmWobble->turn(change.id + 1, change.value);
              if (change.type == 4)
                rfmWobble->turn(change.id, change.value);
            }
            if (hasHostPresetCatalog() && requestedSlot >= 0) {
              constexpr std::array<uint16_t, 407> clipperPrograms{{
#include "clipper_host_programs.inc"
              }};
              const int id = requestedSlot;
              const bool clipper = name == clipperHostName;
              if (name == kickHostName) {
                if (rfmWobble->call("rfm1_rack_factory_preset", {id}, true))
                  selectedNative = id;
              } else if (isAppHost(name)) {
                if (rfmWobble->call("rfm1_efm_select", {id}, true))
                  selectedNative = id;
              } else if (!clipper || id < int(clipperPrograms.size())) {
                const int address = clipper ? clipperPrograms[id] : id;
                const int bankSize = clipper ? 128 : 100;
                const uint8_t bank = uint8_t(address / bankSize);
                for (const uint8_t byte : {uint8_t(0xb0), uint8_t(0), bank,
                                           uint8_t(0xb0), uint8_t(32), bank,
                                           uint8_t(0xc0), uint8_t(address % bankSize)})
                  rfmWobble->midiByte(byte);
                selectedNative = id;
              }
              requestedSlot = -1;
            }
            if (name == ghoulHostName)
              advanceGhoulHostSelection();
            advanceSceneRecall(128);
            rfmWobble->block();
            for (int i=0;i<128 && !audio.full();i++) {
              const auto frame = rfmWobble->sample(i);
              audio.push({frame[0],frame[1]});
            }
            if (steady_clock::now() >= viewAt) {
              rfmWobble->display(lcd.data());
              if (name == kickHostName)
                selectedNative = rfmWobble->call("rfm1_rack_active_factory", {}, true);
              if (isAppHost(name))
                selectedNative = rfmWobble->call("rfm1_efm_current", {}, true);
              viewAt = steady_clock::now() + milliseconds(40);
            }
          } catch (const std::exception& error) {
            status = "Host render halted";
            WARN("Wobble host render: %s", error.what());
          }
        } else if (!rfmWobble && core && status == "Running" && audio.size() < 1024) {
          idle = false;
          if (!usbAttached && (usbMidiInput || nativeAudioInput || dreams || juno106 || usbOutputEnabled.load())) {
            if (nativeAudioInput) fm_enable_audio_input(core);
            fm_usb(core);
            usbAttached = true;
          }
          while (!events.empty())
            applyEvent(events.shift());
          const int16_t *p = nullptr;
          if (nativeAudioInput && !audioInput.empty()) {
            std::array<int16_t, 512> pcm;
            size_t frames = 0;
            auto sample = [](float voltage) {
              if (!std::isfinite(voltage)) return int16_t(0);
              return int16_t(std::lround(clamp(voltage * 6553.6f, -32768.f, 32767.f)));
            };
            while (frames < pcm.size() / 2 && !audioInput.empty()) {
              const auto input = audioInput.shift();
              pcm[2 * frames] = sample(input.l);
              pcm[2 * frames + 1] = sample(input.r);
              ++frames;
            }
            fm_audio_input(core, pcm.data(), frames);
          }
          if (!dreams)
            advancePreset();
          int count = fm_step(core, &p);
          advanceSceneRecall(count);
          advanceMotion(count);
          // Mutable Dreams answers Rack's scene query in fm_step().
          // Read its acknowledgement before fm_tx discards editor SysEx.
          if (dreams)
            advancePreset();
          if (bubbaLoaded)
            bubbaChannel = fm_bubba_track(core);
          advanceShortcuts();
          advanceEffects();
          advanceFeluccaValue();
          advanceExperimental();
          advanceUserSound();
          if (usbAttached) {
            MidiPacket packet{};
            size_t n = 0;
            while ((n = fm_tx(core, packet.data, 3)) != 0) {
              packet.size = (uint8_t)n;
              if (usbOutputEnabled.load() && !firmwareMidi.full())
                firmwareMidi.push(packet);
            }
          }
          if (count < 0) {
            status = "Firmware halted";
            if (experimentalSelection.type) {
              experimentalSelection = {};
              experimentalCommand = {};
              experimentalMessage = "Firmware halted";
            }
          }
          // Bubba emits silent DMA blocks while its UI handles startup and
          // preset recalls. Run through those without buffering silence.
          // Audio already present in the FIFO and nonzero blocks play normally.
          const bool bubbaWaiting = bubbaLoaded && count > 0 && fm_bubba_fast_silence(core) &&
            (!fm_bubba_panel_ready(core) || !fm_usb_ready(core) || bubbaRecall >= 0 ||
             fm_bubba_note_waiting(core));
          if (!bubbaWaiting || std::any_of(p, p + count * 2, [](int16_t sample) { return sample != 0; }))
            for (int i = 0; i < count && !audio.full(); i++)
              audio.push({p[2 * i] / 32768.f, p[2 * i + 1] / 32768.f});
          if (steady_clock::now() >= viewAt) {
            fm_lcd(core, lcd.data());
            aprilHomeView = fm_april_home_view(core);
            baudFxView = fm_baud_fx_view(core);
            feluccaFxView = fm_felucca_fx_view(core);
            baudFxDetail = fm_baud_fx_detail(core);
            viewAt = steady_clock::now() + milliseconds(40);
          }
        }
      }
      if (idle)
        std::this_thread::sleep_for(microseconds(300));
    }
  }
  void event(int t, int id, int value = 0) {
    if (firmwareLoaded && !events.full())
      events.push({t, id, value});
  }
  std::atomic<bool> noteHold{false};
  struct KeyState {
    std::bitset<128> down, sustained;
  };
  std::array<KeyState, 16> keyStates{};
  std::array<int, 4> gateChannels{};
  bool previousHold = false;
  void sendNote(int ch, int pitch, int velocity, bool on) {
    event(0, (on ? 0x90 : 0x80) | ch);
    event(0, pitch);
    event(0, velocity);
  }
  bool releaseSustained(int ch) {
    auto &keys = keyStates[ch].sustained;
    if (events.capacity() < 3 * keys.count())
      return false;
    if (keys.any()) {
      for (int pitch = 0; pitch < 128; ++pitch)
        if (keys.test(pitch))
          sendNote(ch, pitch, 0, false);
      keys.reset();
    }
    return true;
  }
  bool handleNote(int ch, int pitch, int velocity, bool on) {
    if (events.capacity() < 3)
      return false;
    auto &state = keyStates[ch];
    if (on) {
      if (state.down.none() && state.sustained.any()) {
        if (events.capacity() < 3 * (1 + state.sustained.count()))
          return false;
        releaseSustained(ch);
      } else if (state.sustained.test(pitch)) {
        if (events.capacity() < 6)
          return false;
        sendNote(ch, pitch, 0, false);
        state.sustained.reset(pitch);
      }
      state.down.set(pitch);
    } else {
      bool wasDown = state.down.test(pitch);
      state.down.reset(pitch);
      if (noteHold && (wasDown || state.sustained.test(pitch))) {
        state.sustained.set(pitch);
        return true;
      }
    }
    sendNote(ch, pitch, velocity, on);
    return true;
  }
  int pitchGateChannel() const {
    if (bubbaLoaded && followBubbaTrack) {
      const int track = bubbaChannel.load();
      if (track >= 0) return track;
    }
    const int browser = sloopBrowserChannel.load();
    return sloopLoaded && followSloopBrowser && browser >= -1 ? browser : channel.load();
  }
  bool defaultOutputRouting(const FM1* other) const {
    return other && !(monoOutputPairs.load() & 3u) && routes[0] == 1 && routes[1] == 0 &&
        routes[2] == 0 && routes[3] == 0 && other->routes[0] == 0 &&
        other->routes[1] == 1 && other->routes[2] == 0 && other->routes[3] == 0;
  }
  // A single cable on either jack separates the whole stereo pair.
  float pair2Fold = -1.f;
  void process(const ProcessArgs &args) override {
    auto *other = secondSlot.load();
    const bool dualAudio = other && other->firmwareLoaded.load();
    const bool choosing = slotChooser.load();
    const int focus = editorSlot.load();
    const int position = EncoderQuantity::position(params[4].getValue());
    if (choosing && EncoderQuantity::difference(position, lastSlotSelect))
      slotHighlight = EncoderQuantity::difference(position, lastSlotSelect) > 0 ? 1 : 0;
    lastSlotSelect = position;
    int lanesA = 15, lanesB = 0;
    if (dualAudio || explicitPitchRouting) {
      lanesA = 0;
      for (int i = 0; i < 4; ++i) {
        const int route = laneSlots[i].load();
        if (route & 1) lanesA |= 1 << i;
        if (route & 2) lanesB |= 1 << i;
      }
    }
    const unsigned modes = inputGateModes.load(std::memory_order_relaxed);
    const unsigned changed = observedInputModes < 0 ? 0 : unsigned(observedInputModes) ^ modes;
    observedInputModes = modes;
    std::array<float, modulation::sourceCount> inputValues{};
    std::array<float, 2> preceding{};
    std::array<bool, 2> precedingSuppressed{};
    unsigned suppressed = 0;
    std::array<float, 4> pitch{}, gate{};
    for (int jack = 0; jack < modulation::sourceCount; ++jack) {
      const unsigned bit = 1u << jack;
      const bool digital = modes & bit;
      float voltage = inputs[jack].getNormalVoltage(preceding[digital]);
      if (!std::isfinite(voltage)) voltage = 0.f;
      preceding[digital] = voltage;
      if (changed & bit) {
        if (voltage > .1f) inputHeldDuringChange |= bit;
        sourceHigh[jack] = false;
      }
      if (voltage <= .1f) inputHeldDuringChange &= ~bit;
      const bool blocked = (inputHeldDuringChange & bit) ||
          (!inputs[jack].isConnected() && precedingSuppressed[digital]);
      precedingSuppressed[digital] = blocked;
      if (blocked) suppressed |= bit;
      inputValues[jack] = voltage;
      // The old lane assignment still refers to the existing pitch/gate port IDs.
      if (jack < 4 && !digital) pitch[jack] = voltage;
      if (jack >= 4 && digital && !blocked) gate[jack - 4] = voltage;
    }
    modulation::Values modulationValues;
    evaluateModulation(inputValues, modes, suppressed, other, modulationValues);
    advanceMix(args.sampleTime);
    smoothedCrossfade = smoothGain(smoothedCrossfade,params[CROSSFADE].getValue(),args.sampleTime);
    const float crossfade = dualAudio ? clamp(smoothedCrossfade +
        modulationValues.sum[modulation::Crossfade], -1.f, 1.f) : 0.f;
    const unsigned outputModes = monoOutputPairs.load(std::memory_order_relaxed);
    const unsigned audioSlots = stereoInputSlots.load(std::memory_order_relaxed);
    processFirmware(args, *this, lanesA, !choosing && focus == 0, pitch, gate,
                    1.f - std::max(0.f, crossfade), modulationValues, outputModes, audioSlots & 1u);
    if (other)
      other->processFirmware(args, *this, lanesB, !choosing && focus == 1, pitch, gate,
                             1.f + std::min(0.f, crossfade), modulationValues, outputModes, audioSlots & 2u);
    if (!dualAudio) {
      pair2Fold = -1.f;
      applyStereoOutputPan(outputModes,args.sampleTime);
      return;
    }
    const bool defaultOutputs = defaultOutputRouting(other);
    if (defaultOutputs) {
      const float target = foldUnpatchedB.load(std::memory_order_relaxed) &&
          !outputs[2].isConnected() && !outputs[3].isConnected() ? 1.f : 0.f;
      pair2Fold = pair2Fold < 0.f ? target : smoothGain(pair2Fold, target, args.sampleTime);
    } else {
      pair2Fold = -1.f;
    }
    for (int i = 0; i < OUTPUTS; ++i) {
      const float slotA = outputs[i].getVoltage();
      const float slotB = other->outputs[i].getVoltage();
      // Shared monitoring passes the input once at the stronger gain.
      const bool sharedInput = outputRoute(i, outputModes) == 2 && other->outputRoute(i, outputModes) == 2;
      outputs[i].setVoltage(sharedInput
          ? (std::abs(slotA) >= std::abs(slotB) ? slotA : slotB)
          : slotA + slotB);
    }
    if (defaultOutputs) {
      for (int channel = 0; channel < 2; ++channel) {
        const float slotB = outputs[channel + 2].getVoltage();
        outputs[channel].setVoltage(outputs[channel].getVoltage() + slotB * pair2Fold);
        outputs[channel + 2].setVoltage(slotB * (1.f - pair2Fold));
      }
    }
    applyStereoOutputPan(outputModes,args.sampleTime);
  }
  void applyStereoOutputPan(unsigned modes, float sampleTime) {
    const bool recall = recallStereoPan.load(std::memory_order_relaxed) &&
        recallStereoPan.exchange(false,std::memory_order_acquire);
    for (int jack=0; jack<OUTPUTS; jack+=2) {
      for (int input=jack; input<jack+2; ++input) {
        const float right = (stereoInputPan[input].load(std::memory_order_relaxed)+1.f)*.5f;
        stereoRightGain[input] = recall ? right : smoothGain(stereoRightGain[input],right,sampleTime);
      }
      if (modes & (1u << (jack/2))) continue;
      const float leftToRight=stereoRightGain[jack], rightToRight=stereoRightGain[jack+1];
      if (leftToRight==0.f && rightToRight==1.f) continue;
      const float left=outputs[jack].getVoltage(), right=outputs[jack+1].getVoltage();
      outputs[jack].setVoltage(left*(1.f-leftToRight)+right*(1.f-rightToRight));
      outputs[jack+1].setVoltage(left*leftToRight+right*rightToRight);
    }
  }
  static float smoothGain(float value, float target, float sampleTime) {
    return std::abs(target - value) < 1e-5f ? target
        : value + (target - value) * std::min(1.f, sampleTime * 200.f);
  }
  static constexpr const char* setupTooltip = "Click for setups";
  static constexpr int panelEncoders[] = {2, 3, 4, 5, 0};
  bool queuePanelEncoder(int index, int delta) {
    if (index == 4 && picking) {
      browseDelta.fetch_add(delta);
      return true;
    }
    if (events.full()) return false;
    static constexpr int navigation[] = {0, 6, 1};
    if (index == 4 && hostPresetNavigation.load(std::memory_order_relaxed)) {
      static constexpr int hostNavigation[] = {2, 0, 1};
      event(4, hostNavigation[fifth.load()], delta);
    } else {
      event(1, index == 4 ? navigation[fifth.load()] : panelEncoders[index], delta);
    }
    return true;
  }

  void processFirmware(const ProcessArgs &args, FM1 &panel, int pitchLanes, bool panelFocus,
                       const std::array<float, 4>& pitch, const std::array<float, 4>& gate,
                       float crossfadeGain, modulation::Values& mod, unsigned outputModes, bool feedStereoInput) {
    const unsigned current = generation.load();
    const bool replaced = current != seen;
    if (replaced) {
      if (seen != 0) {
        replacementTail = previousSynth;
        replacementMix = 1.f;
      }
      seen = current;
      audio.clear();
      previousAudioInput = {};
      held.fill(-1);
      keyStates = {};
      midiHeld = {};
      pendingMidiInput = false;
      gateNotesReady = false;
      modEncoderPosition.fill(0);
      for (int i = 0; i < 5; i++)
        lastKnob[i] = EncoderQuantity::position(panel.params[i].getValue());
      phase = 0;
      a = b = {};
    }
    if (noteHold) {
      previousHold = true;
    } else if (previousHold) {
      previousHold = false;
      for (int ch = 0; ch < 16; ++ch)
        if (!releaseSustained(ch))
          previousHold = true;
    }
    if (shrub && events.capacity() >= 2) {
      int slot = program.exchange(-1);
      if (slot >= 0) {
        event(0, 0xc0 | channel.load());
        event(0, slot);
        lastShrubProgram = slot;
      }
    }
    unsigned holdMask = longPanelKeys.exchange(0);
    unsigned keyMask = panelKeys.exchange(0) | holdMask;
    for (int key = 0; key < 14; ++key) {
      if (keyMask & (1u << key)) {
        if (!panelPulse[key])
          event(2, key, 1);
        panelPulse[key] = int(args.sampleRate * ((holdMask & (1u << key)) ? .9f : .075f));
      }
      if (panelPulse[key] && --panelPulse[key] == 0)
        event(2, key, 0);
    }
    // The overview keeps the last edited slot as the target of the four
    // performance knobs. The fifth knob and buttons retain overview navigation.
    const bool encoderFocus = panel.editorSlot.load() == (nestedEngine ? 1 : 0);
    for (int i = 0; i < 5; i++) {
      const int val = EncoderQuantity::position(panel.params[i].getValue());
      const bool tracking = i == 4 ? panelFocus && hadPanelFocus : encoderFocus && hadEncoderFocus;
      const int delta = tracking ? EncoderQuantity::difference(val, lastKnob[i]) : 0;
      if (!tracking || (delta && queuePanelEncoder(i, delta))) lastKnob[i] = val;
      const bool down = panelFocus && panel.params[BUTTON + i].getValue() > .5f &&
          (hadPanelFocus || lastButton[i]);
      if (down != lastButton[i]) {
        if (i >= 2) event(3, i, down);
        else event(2, keys[i].load(), down);
        lastButton[i] = down;
      }
    }
    hadPanelFocus = panelFocus;
    hadEncoderFocus = encoderFocus;
    const int modSlot = nestedEngine ? 1 : 0;
    const float pitchOffset = clamp(mod.sum[modSlot ? modulation::PitchB : modulation::PitchA], -5.f, 5.f);
    if (--modEncoderTimer <= 0) {
      modEncoderTimer = std::max(1, int(args.sampleRate / 200.f));
      const int first = modSlot ? modulation::KnobB1 : modulation::KnobA1;
      for (int i = 0; i < 5; ++i) {
        const int target = int(std::lround(clamp(mod.sum[first + i], -1.f, 1.f) * 24.f));
        const int delta = target - modEncoderPosition[i];
        if (delta && !events.full()) {
          // K5 always drives the firmware's main encoder, never Rack's browser or menu.
          event(1, panelEncoders[i], delta);
          modEncoderPosition[i] = target;
        }
      }
    }
    auto& gateNotes = mod.notes[modSlot];
    for (int i = 0; i < 4; i++) {
      int mapping = cvRoute[i].load();
      const bool receives = (pitchLanes & (1 << i)) != 0;
      if (mapping && receives) {
        int target = (int)std::lround(clamp(pitch[i], -5.f, 5.f) * 12);
        if (target != cvSteps[i])
          event(1, mapping + 1, target - cvSteps[i]);
        cvSteps[i] = target;
      }
      const float g = receives ? gate[i] : 0.f;
      if (held[i] >= 0 && g <= .1f)
        held[i] = -1;
      if (held[i] < 0 && g >= 1.f) {
        held[i] = clamp((int)std::lround(60 + 12 * ((mapping ? 0.f : pitch[i]) + pitchOffset)), 0, 127);
        gateChannels[i] = pitchGateChannel();
      }
      gateNotes[i] = gateChannels[i] >= 0 && held[i] >= 0 ? 128 * gateChannels[i] + held[i] : -1;
    }
    if (!gateNotesReady) {
      deliveredGateNotes.fill(-1);
      gateNotesReady = true;
    }
    if (gateNotes != deliveredGateNotes) {
      // Reconcile the union of held notes, with enough FIFO space to retry a release.
      auto release = [&](int note) {
        return midiHeld[note / 128].test(note % 128) ||
            handleNote(note / 128, note % 128, 0, false);
      };
      auto attack = [&](int note) {
        return midiHeld[note / 128].test(note % 128) ||
            handleNote(note / 128, note % 128, 100, true);
      };
      for (int note : deliveredGateNotes)
        if (note >= 0 && std::find(gateNotes.begin(), gateNotes.end(), note) == gateNotes.end() && release(note))
          std::replace(deliveredGateNotes.begin(), deliveredGateNotes.end(), note, -1);
      for (int note : gateNotes) {
        if (note < 0 || std::find(deliveredGateNotes.begin(), deliveredGateNotes.end(), note) != deliveredGateNotes.end())
          continue;
        auto free = std::find(deliveredGateNotes.begin(), deliveredGateNotes.end(), -1);
        if (free != deliveredGateNotes.end() && attack(note)) *free = note;
      }
      // Canonicalize the cache only when both sets agree, including overlapping routes.
      const auto containsAll = [](const auto& from, const auto& in) {
        return std::all_of(from.begin(), from.end(), [&](int note) {
          return note < 0 || std::find(in.begin(), in.end(), note) != in.end();
        });
      };
      if (containsAll(gateNotes, deliveredGateNotes) && containsAll(deliveredGateNotes, gateNotes))
        deliveredGateNotes = gateNotes;
    }
    const unsigned performanceDevice = midiInput.selection.load();
    const int performanceProfile = midiInput.physicalFM1.load() ? clipperProfile.load() : FirmwareCC;
    if (observedPerformanceDevice != performanceDevice || observedPerformanceProfile != performanceProfile) {
      for (auto& values : clipperCCValues) values.fill(-1);
      observedPerformanceDevice = performanceDevice;
      observedPerformanceProfile = performanceProfile;
    }
    auto &msg = inputMessage;
    while (pendingMidiInput || midiInput.tryPop(&msg, args.frame)) {
      pendingMidiInput = true;
      if (msg.bytes.size() > 2048) {
        pendingMidiInput = false;
        continue;
      }
      if (msg.bytes.size() == 3) {
        int type = msg.bytes[0] & 0xf0, ch = msg.bytes[0] & 15;
        if ((type == 0x80 || type == 0x90) && msg.bytes[1] < 128 && msg.bytes[2] < 128) {
          const bool on = type == 0x90 && msg.bytes[2] != 0;
          const int note = ch * 128 + msg.bytes[1];
          const bool gated = std::find(deliveredGateNotes.begin(), deliveredGateNotes.end(), note) != deliveredGateNotes.end();
          if (!gated && !handleNote(ch, msg.bytes[1], msg.bytes[2], on))
            break;
          midiHeld[ch].set(msg.bytes[1], on);
          pendingMidiInput = false;
          continue;
        }
        if (performanceProfile != FirmwareCC && type == 0xb0 && msg.bytes[2] < 128) {
          static constexpr std::array<std::array<int,4>,ClipperWaveHome+1> controlsByProfile{{
            {-1, -1, -1, -1},
            {16, 17, 18, 19},
            {74, 71, 16, 17},
            {-1, 74, 73, 72},
            {74, 71, 73, 72},
            {-1, 74, 71, -1},
          }};
          const auto& controls = controlsByProfile[performanceProfile];
          const auto knob = std::find(controls.begin(), controls.end(), msg.bytes[1]);
          if (knob != controls.end()) {
            const int index = int(knob - controls.begin());
            auto& previous = clipperCCValues[ch][index];
            const int value = msg.bytes[2];
            const int delta = previous < 0 ? 0 : value - previous;
            if (encoderFocus && delta) {
              if (!queuePanelEncoder(index, delta)) break;
              auto& parameter = panel.params[index];
              const int position = EncoderQuantity::position(parameter.getValue() + delta);
              parameter.setValue(position);
              lastKnob[index] = position;
            }
            previous = value;
            pendingMidiInput = false;
            continue;
          }
        }
        if (type == 0xb0 && events.capacity() >= msg.bytes.size() &&
            (msg.bytes[1] == 120 || msg.bytes[1] == 123)) {
          keyStates[ch] = {};
          midiHeld[ch].reset();
          for (auto& note : deliveredGateNotes)
            if (note >= 0 && note / 128 == ch) note = -1;
        }
      }
      if (events.capacity() < msg.bytes.size()) break;
      if (performanceProfile != FirmwareCC && msg.bytes.size() == 2 &&
          (msg.bytes[0] & 0xf0) == 0xc0) clipperCCValues[msg.bytes[0] & 15].fill(-1);
      for (auto byte : msg.bytes)
        event(0, byte);
      pendingMidiInput = false;
    }
    usbOutputEnabled.store(midiOutput.getDeviceId() >= 0);
    while (!firmwareMidi.empty()) {
      auto packet = firmwareMidi.shift();
      midi::Message outgoing;
      outgoing.bytes.assign(packet.data, packet.data + packet.size);
      outgoing.frame = args.frame;
      midiOutput.sendMessage(outgoing);
    }
    if (timing[0].process(panel.inputs[CLOCK].getVoltage(), .1f, 1.f))
      event(0, 0xf8);
    if (timing[1].process(panel.inputs[RESET].getVoltage(), .1f, 1.f)) {
      event(0, 0xfc);
      event(0, 0xfa);
    }
    Frame thru{
        panel.inputs[AUDIO].getVoltage(),
        panel.inputs[AUDIO].getVoltage(panel.inputs[AUDIO].getChannels() > 1 ? 1 : 0)};
    const bool captureInput=nativeAudioInput.load();
    const int inputSlot=nestedEngine ? 1 : 0;
    if (captureInput) {
      const float target=feedStereoInput ? panel.stereoInputTrim[inputSlot].load(std::memory_order_relaxed) : 0.f;
      smoothedInputTrim=replaced ? target : smoothGain(smoothedInputTrim,target,args.sampleTime);
    }
    const Frame firmwareInput{thru.l*smoothedInputTrim,thru.r*smoothedInputTrim};
    const float step = 44100.f * args.sampleTime;
    phase += step;
    while (phase >= 1) {
      phase -= 1;
      if (captureInput && !audioInput.full()) {
        const auto t = 1.f - phase / step;
        audioInput.push({previousAudioInput.l + (firmwareInput.l - previousAudioInput.l) * t,
                         previousAudioInput.r + (firmwareInput.r - previousAudioInput.r) * t});
      }
      a = b;
      b = audio.empty() ? Frame{} : audio.shift();
    }
    previousAudioInput = firmwareInput;
    Frame synth{5 * (a.l + (b.l - a.l) * phase),
                5 * (a.r + (b.r - a.r) * phase)};
    if (replacementMix > 0.f) {
      // Keep a replacement from jumping directly from the old waveform to silence.
      synth.l += (replacementTail.l - synth.l) * replacementMix;
      synth.r += (replacementTail.r - synth.r) * replacementMix;
      replacementMix = std::max(0.f, replacementMix - args.sampleTime * 400.f);
    }
    previousSynth = synth;
    const int slot = nestedEngine ? 1 : 0;
    smoothedLevel = smoothGain(smoothedLevel,panel.params[mixParam(slot, LEVEL)].getValue(),args.sampleTime);
    smoothedPan = smoothGain(smoothedPan,panel.params[mixParam(slot, PAN)].getValue(),args.sampleTime);
    smoothedMute = smoothGain(smoothedMute,
        panel.params[mixParam(slot, MUTE)].getValue() >= .5f ? 0.f : 1.f,args.sampleTime);
    const float level = clamp(smoothedLevel + 1.5f * mod.sum[slot ? modulation::LevelB : modulation::LevelA],
                              0.f,1.5f) * smoothedMute * crossfadeGain;
    const float pan = clamp(smoothedPan + mod.sum[slot ? modulation::PanB : modulation::PanA],-1.f,1.f);
    const Frame mixGain{level*(1.f-std::max(0.f,pan)),level*(1.f+std::min(0.f,pan))};
    for (int jack = 0; jack < OUTPUTS; ++jack) {
      const int route = outputRoute(jack, outputModes);
      const Frame frame = route == 1 ? synth : route == 2 ? thru : Frame{};
      const float left = frame.l * mixGain.l;
      const float right = frame.r * mixGain.r;
      const bool mono = outputModes & (1u << (jack / 2));
      outputs[jack].setVoltage(mono ? (left + right) * .5f : jack % 2 ? right : left);
    }
    meterPeak = std::max({meterPeak, std::abs(synth.l * mixGain.l),
                          std::abs(synth.r * mixGain.r)});
    if (++meterSamples >= unsigned(std::max(1.f, args.sampleRate * .01f))) {
      meterVoltage.store(std::max(meterPeak, meterVoltage.load(std::memory_order_relaxed) * .94f),
                         std::memory_order_relaxed);
      meterSamples = 0;
      meterPeak = 0.f;
    }
  }
  json_t *dataToJson() override { return saveState(true); }

  json_t *saveState(bool shareFirmware, const std::map<std::string, BankEntry>* firstBank = nullptr, bool activeEngineOnly = false) {
    std::map<std::string, BankEntry> savedBank;
    bool omittedFactory = restoreFactoryBrowser.load();
    std::vector<uint8_t> savedPackage, savedFlash, savedHostFlash;
    std::string savedName, savedKey, savedDirectory, savedUserPresetName;
    int savedSelection = -1;
    int savedAction = 0, savedUserSound = -1;
    bool userPresetsReady = false;
    std::array<knob_motion::Timeline,4> savedMotion;
    {
      std::lock_guard<std::mutex> lock(guard);
      for (unsigned i=0; i<savedMotion.size(); ++i)
        savedMotion[i] = motionTracks[i].timeline;
      if (!activeEngineOnly) for (const auto& item : bank) {
        const auto& entry = item.second;
        if (shareFirmware && entry.factoryBrowserEntry && item.first != bankKey &&
            entry.flash.empty() && entry.hostFlash.empty() && entry.hostPreset < 0 &&
            entry.midiChannel < 0 && !entry.userPresetsReady) {
          omittedFactory = true;
          continue;
        }
        savedBank.insert(item);
      }
      savedPackage = package;
      savedName = name;
      savedKey = bankKey;
      savedDirectory = directory;
      savedSelection = selectedNative;
      savedAction = selectedExperimentalAction;
      savedUserSound = selectedUserSound;
      savedUserPresetName = userPresetName;
      userPresetsReady = hasUserSoundBank() && !legacyUserPresetsPending;
      if (shrub) savedSelection = lastShrubProgram.load();
      if (storesHostFlash()) {
        try {
          savedHostFlash = rfmWobble->snapshotFlash();
          if (isAppHost(name))
            savedSelection = rfmWobble->call("rfm1_efm_current", {}, true);
        } catch (const std::exception& error) {
          WARN("Could not save host engine state: %s", error.what());
          if (activeEngineOnly) return nullptr;
        }
      } else if (core) {
        const uint8_t *data = nullptr;
        size_t n = fm_snapshot(core, &data);
        if (n)
          savedFlash.assign(data, data + n);
      }
    }
    auto *root = json_object();
    if (!nestedEngine) {
      std::lock_guard<std::mutex> lock(mixMotionGuard);
      auto *loops = json_object();
      for (int id=SLOT_MIX; id<=CROSSFADE; ++id) {
        const auto &take = mixLoops[id-SLOT_MIX];
        if (!take.points.empty())
          json_object_set_new(loops,std::to_string(id).c_str(),knob_motion::serialize(take));
      }
      json_object_set_new(root,"mixMotion",loops);
      json_object_set_new(root,"mixMotionPlaying",json_integer(mixPlaying.load()));
    }
    if (std::any_of(savedMotion.begin(),savedMotion.end(),[](const auto &track) { return !track.points.empty(); })) {
      auto *motion = json_array();
      for (const auto &track : savedMotion)
        json_array_append_new(motion,track.points.empty() ? json_null() : knob_motion::serialize(track));
      json_object_set_new(root,"knobMotion",motion);
    }
    auto put = [&](const char *key, const std::string &value) {
      json_object_set_new(root, key, json_string(value.c_str()));
    };
    put("name", savedName);
    put("package", string::toBase64(savedPackage));
    if (!savedFlash.empty())
      put("flash", string::toBase64(savedFlash));
    if (!savedHostFlash.empty())
      put("hostFlash", string::toBase64(savedHostFlash));
    auto *r = json_array();
    for (auto &x : routes)
      json_array_append_new(r, json_integer(x.load()));
    json_object_set_new(root, "routes", r);
    auto *k = json_array();
    for (auto &x : keys)
      json_array_append_new(k, json_integer(x.load()));
    json_object_set_new(root, "keys", k);
    json_object_set_new(root, "shortcutMappings", json_true());
    json_object_set_new(root, "channel", json_integer(channel));
    json_object_set_new(root, "followSloopBrowser", json_boolean(followSloopBrowser));
    json_object_set_new(root, "followBubbaTrack", json_boolean(followBubbaTrack));
    if (sloopLoaded)
      json_object_set_new(root, "sloopBrowserChannel", json_integer(sloopBrowserChannel));
    json_object_set_new(root, "mhz", json_integer(clockMHz));
    json_object_set_new(root, "navigation", json_integer(fifth));
    put("directory", savedDirectory);
    if (!nestedEngine && !setupPath.empty()) put("setupPath",setupPath);
    put("bankKey", savedKey);
    json_object_set_new(root, "noteHold", json_boolean(noteHold.load()));
    json_t *entries = json_object();
    for (const auto &it : savedBank) {
      auto *obj = json_object();
      if (it.first == savedKey && it.second.bytes == savedPackage)
        json_object_set_new(obj, "active", json_true());
      else if (firstBank && firstBank->count(it.first) &&
               firstBank->at(it.first).bytes == it.second.bytes)
        json_object_set_new(obj, "sameFirmwareAsA", json_true());
      else
        json_object_set_new(
            obj, "bytes",
            json_string(string::toBase64(it.second.bytes).c_str()));
      if (it.second.hostPreset >= 0)
        json_object_set_new(obj, "hostPreset", json_integer(it.second.hostPreset));
      json_object_set_new(obj, "channel", json_integer(it.second.midiChannel));
      if (it.second.userPresetsReady) json_object_set_new(obj,"userPresetLibraryReady",json_true());
      if (!it.second.flash.empty())
        json_object_set_new(
            obj, "flash",
            json_string(string::toBase64(it.second.flash).c_str()));
      if (!it.second.hostFlash.empty() && it.first != savedKey)
        json_object_set_new(obj, "hostFlash", json_string(string::toBase64(it.second.hostFlash).c_str()));
      json_object_set_new(entries, it.first.c_str(), obj);
    }
    json_object_set_new(root, "engineBank", entries);
    if (omittedFactory) json_object_set_new(root, "factoryBrowser", json_true());
    json_object_set_new(root, "midiIn", midiInput.toJson());
    json_object_set_new(root, "clipperEncoderProfile", json_integer(clipperProfile.load()));
    json_object_set_new(root, "midiThru", midiOutput.toJson());
    auto *cv = json_array();
    for (auto &x : cvRoute)
      json_array_append_new(cv, json_integer(x.load()));
    json_object_set_new(root, "cvRouting", cv);
    if (!nestedEngine && stereoInputSlots != 3u)
      json_object_set_new(root,"stereoInputSlots",json_integer(stereoInputSlots.load()));
    if (!nestedEngine && (stereoInputTrim[0]!=1.f || stereoInputTrim[1]!=1.f))
      json_object_set_new(root,"stereoInputTrim",
          json_pack("[ff]",double(stereoInputTrim[0].load()),double(stereoInputTrim[1].load())));
    if (!nestedEngine)
      json_object_set_new(root, "foldUnpatchedB", json_boolean(foldUnpatchedB.load()));
    if (!nestedEngine && monoOutputPairs)
      json_object_set_new(root, "monoOutputPairs", json_integer(monoOutputPairs.load()));
    if (!nestedEngine) {
      auto* pans = json_array();
      bool custom=false;
      for (int input=0; input<OUTPUTS; ++input) {
        const float pan=stereoInputPan[input].load(std::memory_order_relaxed);
        json_array_append_new(pans,json_real(pan));
        custom |= pan!=defaultStereoInputPan(input);
      }
      if (custom) json_object_set_new(root,"stereoOutputPan",pans);
      else json_decref(pans);
    }
    if (std::any_of(monoRoutes.begin(), monoRoutes.end(), [](const auto& route) { return route >= 0; })) {
      auto* jacks = json_array();
      for (const auto& route : monoRoutes)
        json_array_append_new(jacks, json_integer(route.load()));
      json_object_set_new(root, "monoOutputRoutes", jacks);
    }
    if (!nestedEngine && inputGateModes != defaultInputModes)
      json_object_set_new(root, "modulationInputModes", json_integer(inputGateModes.load()));
    const bool hasSavedRoutes = !nestedEngine && std::any_of(modRoutes.begin(), modRoutes.end(),
        [](const auto& route) { return route.load(std::memory_order_relaxed) != 0; });
    if (hasSavedRoutes) {
      auto* matrix = json_array();
      for (int i = 0; i < modulation::routeCount; ++i) {
        const auto route = modulationRoute(i);
        json_array_append_new(matrix, json_pack("[iiiii]", route.source, route.target,
                                                route.depth, route.note, route.channel));
      }
      json_object_set_new(root, "modulation", matrix);
    }
    if (explicitPitchRouting && !nestedEngine) {
      auto* lanes = json_array();
      for (const auto& route : laneSlots)
        json_array_append_new(lanes, json_integer(route.load()));
      json_object_set_new(root, "pitchGate", lanes);
    }
    if (auto *other = activeEngineOnly ? nullptr : secondSlot.load()) {
      auto *slots = json_object();
      json_object_set_new(slots, "b", other->saveState(shareFirmware, shareFirmware ? &savedBank : nullptr));
      auto *lanes = json_array();
      for (auto &route : laneSlots)
        json_array_append_new(lanes, json_integer(route.load()));
      json_object_set_new(slots, "pitchGate", lanes);
      json_object_set_new(slots, "editor", json_integer(editorSlot.load()));
      json_object_set_new(root, "slots", slots);
    }
    if (userPresetsReady) json_object_set_new(root,"userPresetLibraryReady",json_true());
    if (savedUserSound >= 0) {
      json_object_set_new(root, "userSoundSelection", json_integer(savedUserSound));
      if (!savedUserPresetName.empty()) put("userPresetName",savedUserPresetName);
    } else if (savedSelection >= 0 && savedName != kickHostName && (nestedEngine || secondSlot.load() || savedName == "FMini-1 Host Audition" || savedName == clipperHostName ||
        savedName == sidouHostName || savedName == ghoulHostName || isAppHost(savedName))) {
      auto *selection = json_array();
      json_array_append_new(selection, json_integer(savedSelection));
      json_array_append_new(selection, json_integer(savedAction));
      json_object_set_new(root, "panelSelection", selection);
    }
    return root;
  }
  void fromJson(json_t* root) override {
    // Old Rack patches may omit the entire data object.
    clipperProfile = FirmwareCC;
    Module::fromJson(root);
  }
  static constexpr const char* setupFormat = "EFM Rack Setup";
  static constexpr uintmax_t maxSetupBytes = 512ull * 1024 * 1024;

  std::string setupName() const {
    return system::getStem(system::getFilename(setupPath));
  }

  bool saveSetup(const std::string& path, bool replace = true) {
    auto* state = saveState(false);
    json_object_del(state,"setupPath");
    if (!json_object_get(state, "slots")) {
      FM1 empty(true);
      json_object_set_new(state, "slots", json_pack("{s:o,s:i}", "b", empty.dataToJson(), "editor", 0));
    }
    auto* mix = json_array();
    for (int id = SLOT_MIX; id <= CROSSFADE; ++id)
      json_array_append_new(mix, json_real(params[id].getValue()));
    auto* document = json_pack("{s:s,s:i,s:o,s:o}", "format", setupFormat,
        "version", 1, "state", state, "mixer", mix);
    auto temporary = presetFiles::fromUtf8(path + ".XXXXXX");
    const int fd = presetFiles::createTemp(temporary);
    bool written = fd >= 0 && json_dumpfd(document, fd, JSON_COMPACT) == 0;
    if (written) {
      const auto size = lseek(fd, 0, SEEK_CUR);
      written = size > 0 && uintmax_t(size) <= maxSetupBytes && presetFiles::flush(fd) == 0;
    }
    if (fd >= 0) {
      const bool closed = close(fd) == 0;
      written = written && closed && presetFiles::publish(temporary, presetFiles::fromUtf8(path), replace);
      presetFiles::cleanup(temporary);
    }
    json_decref(document);
    if (written) setupPath = path;
    return written;
  }

  bool loadSetup(const std::string& path) {
    std::ifstream file(presetFiles::fromUtf8(path), std::ios::binary | std::ios::ate);
    if (!file || file.tellg() <= 0 || uintmax_t(file.tellg()) > maxSetupBytes)
      return false;
    std::string contents(size_t(file.tellg()), '\0');
    file.seekg(0);
    if (!file.read(contents.data(), contents.size()))
      return false;
    std::unique_ptr<json_t, decltype(&json_decref)> document(
        json_loadb(contents.data(), contents.size(), JSON_REJECT_DUPLICATES, nullptr), json_decref);
    auto* root = document.get();
    const char* format = json_string_value(json_object_get(root,"format"));
    auto* version = json_object_get(root,"version");
    auto* state = json_object_get(root,"state");
    auto* mix = json_object_get(root,"mixer");
    auto* second = json_object_get(json_object_get(state,"slots"),"b");
    if (!format || std::string(format) != setupFormat || !json_is_integer(version) ||
        json_integer_value(version) != 1 || !json_is_object(state) || !json_is_object(second) ||
        json_array_size(mix) != CROSSFADE - SLOT_MIX + 1)
      return false;
    for (int id = SLOT_MIX; id <= CROSSFADE; ++id) {
      auto* value = json_array_get(mix,id-SLOT_MIX);
      auto* quantity = getParamQuantity(id);
      if (!json_is_number(value) || json_number_value(value) < quantity->getMinValue() ||
          json_number_value(value) > quantity->getMaxValue())
        return false;
    }
    std::array<CorePtr,2> prepared{CorePtr(nullptr,fm_free),CorePtr(nullptr,fm_free)};
    std::array<std::unique_ptr<RfmPlayer>,2> preparedHosts;
    for (int slot = 0; slot < 2; ++slot) {
      auto* data = slot ? second : state;
      auto* packageField = json_object_get(data,"package");
      auto* flashField = json_object_get(data,"flash");
      auto* label = json_object_get(data,"name");
      auto* mhz = json_object_get(data,"mhz");
      if (!json_is_string(packageField) || !json_is_string(label) ||
          !json_is_integer(mhz) || json_integer_value(mhz) < 60 || json_integer_value(mhz) > 320 ||
          json_string_length(packageField) >= 45 * 1024 * 1024 ||
          (flashField && (!json_is_string(flashField) || json_string_length(flashField) > 45 * 1024 * 1024)))
        return false;
      if (json_string_length(packageField)) {
        auto bytes = string::fromBase64(json_string_value(packageField));
        auto saved = flashField ? string::fromBase64(json_string_value(flashField)) : std::vector<uint8_t>{};
        if (string::toBase64(bytes) != json_string_value(packageField) ||
            (flashField && string::toBase64(saved) != json_string_value(flashField)) ||
            !(prepared[slot] = openCore(bytes, saved, int(json_integer_value(mhz)))))
          return false;
      } else if (flashField && json_string_length(flashField)) {
        return false;
      } else if (std::string(json_string_value(label)) == choralHostName) {
        auto* hostFlashField = json_object_get(data,"hostFlash");
        const auto flash = readHostFlash(hostFlashField);
        if (hostFlashField && (flash.empty() || string::toBase64(flash) != json_string_value(hostFlashField)))
          return false;
        try {
          preparedHosts[slot] = openChoralHost(flash);
        } catch (const std::exception& error) {
          WARN("ChoralRoot setup: %s", error.what());
          return false;
        }
      }
    }
    restoreData(state, &prepared, &preparedHosts);
    for (int id = SLOT_MIX; id <= CROSSFADE; ++id)
      params[id].setValue(float(json_number_value(json_array_get(mix,id-SLOT_MIX))));
    setupPath = path;
    return true;
  }

  void openSetupsMenu() {
    auto* menu = createMenu();
    menu->addChild(createMenuLabel(setupPath.empty() ? "Setups" : setupName()));
    menu->addChild(createMenuItem(setupPath.empty() ? "Save…" : "Save","",[this] { chooseSetup(true); }));
    if (!setupPath.empty())
      menu->addChild(createMenuItem("Save As…","",[this] { chooseSetup(true,true); }));
    menu->addChild(createMenuItem("Load…","",[this] { chooseSetup(false); }));
  }

  void saveSetupFromMenu(const std::string& path, bool replace, bool pickerConfirmed = false) {
    if (replace && !pickerConfirmed) {
      const auto question = "Replace " + system::getStem(system::getFilename(path)) + "?";
      if (!osdialog_message(OSDIALOG_WARNING, OSDIALOG_OK_CANCEL,question.c_str()))
        return;
    }
    if (!saveSetup(path,replace))
      osdialog_message(OSDIALOG_ERROR, OSDIALOG_OK,"Could not save the setup.");
  }

  void chooseSetup(bool save, bool saveAs = false) {
    if (save && !saveAs && !setupPath.empty()) {
      saveSetupFromMenu(setupPath,true);
      return;
    }
    const auto associated = setupPath;
    const bool associatedExists = save && saveAs && !associated.empty() && system::exists(associated);
    const auto suggested = setupPath.empty() ? "My Setup.efmsetup" : system::getFilename(setupPath);
    const auto folder = setupPath.empty() ? std::string{} : system::getDirectory(setupPath);
    auto* filters = osdialog_filters_parse("EFM Rack setup:efmsetup");
    char* selected = osdialog_file(save ? OSDIALOG_SAVE : OSDIALOG_OPEN,
        folder.empty() ? nullptr : folder.c_str(),save ? suggested.c_str() : nullptr,filters);
    osdialog_filters_free(filters);
    if (!selected) return;
    std::string path(selected);
    std::free(selected);
    if (save) {
      // The macOS save panel already confirms the existing prefilled target.
      // An appended extension can point to a different file from the one confirmed.
      const bool pickerConfirmed = associatedExists && path == associated &&
          system::getExtension(path) == ".efmsetup";
      if (system::getExtension(path) != ".efmsetup") path += ".efmsetup";
      saveSetupFromMenu(path,system::exists(path),pickerConfirmed);
    } else if (!loadSetup(path)) {
      osdialog_message(OSDIALOG_ERROR,OSDIALOG_OK,"Could not load the setup.");
    }
  }

  static std::vector<uint8_t> readHostFlash(json_t* value) {
    return json_is_string(value) && json_string_length(value) <= 4 * 1024 * 1024
        ? string::fromBase64(json_string_value(value)) : std::vector<uint8_t>{};
  }

  void dataFromJson(json_t* data) override { restoreData(data); }

  void restoreData(json_t* j, std::array<CorePtr,2>* prepared = nullptr,
                   std::array<std::unique_ptr<RfmPlayer>,2>* preparedHosts = nullptr, json_t* firstSlot = nullptr) {
    if (!nestedEngine) foldUnpatchedB = !json_is_false(json_object_get(j, "foldUnpatchedB"));
    const auto pairModes = json_integer_value(json_object_get(j, "monoOutputPairs"));
    if (!nestedEngine) monoOutputPairs = pairModes >= 0 && pairModes <= 15 ? unsigned(pairModes) : 0;
    if (!nestedEngine) {
      {
        std::lock_guard<std::mutex> lock(mixMotionGuard);
        mixPlaying = 0;
        const auto active = json_integer_value(json_object_get(j,"mixMotionPlaying"));
        auto *loops = json_object_get(j,"mixMotion");
        for (int id=SLOT_MIX; id<=CROSSFADE; ++id) {
          if (!mixRecordable(id)) continue;
          auto &loop = mixLoops[id-SLOT_MIX];
          loop = {};
          auto take = knob_motion::deserialize(json_object_get(loops,std::to_string(id).c_str()));
          if (!take || take->points.front().ms != 0 ||
              std::any_of(take->points.begin(),take->points.end(),[](const auto &p){ return p.position<0; })) continue;
          loop = std::move(*take);
          mixPhase[id-SLOT_MIX] = 0;
          if (active & mixBit(id)) mixPlaying |= mixBit(id);
        }
      }
      auto* inputs = json_object_get(j,"stereoInputSlots");
      const auto mask = json_integer_value(inputs);
      stereoInputSlots = json_is_integer(inputs) && mask>=0 && mask<=3 ? unsigned(mask) : 3u;
      auto* trims=json_object_get(j,"stereoInputTrim");
      for(int slot=0;slot<2;++slot) {
        auto* value=json_array_get(trims,slot);
        const double number=json_number_value(value);
        setStereoInputTrim(slot,json_is_number(value) && std::isfinite(number)
            ? float(std::clamp(number,0.0,1.0)) : 1.f);
      }
      auto* pans = json_object_get(j,"stereoOutputPan");
      for (int input=0; input<OUTPUTS; ++input) {
        auto* value = json_array_get(pans,input);
        const double number = json_number_value(value);
        setStereoInputPan(input,json_is_number(value) && std::isfinite(number)
            ? float(std::clamp(number,-1.0,1.0)) : defaultStereoInputPan(input));
      }
      recallStereoPan.store(true,std::memory_order_release);
    }
    auto* jacks = json_object_get(j, "monoOutputRoutes");
    for (int jack = 0; jack < OUTPUTS; ++jack) {
      auto* value = json_array_get(jacks, jack);
      const auto route = json_integer_value(value);
      monoRoutes[jack] = json_is_integer(value) && route >= -1 && route <= 2 ? int(route) : -1;
    }
    if (!nestedEngine) {
      auto* inputs = json_object_get(j, "modulationInputModes");
      const auto mask = json_integer_value(inputs);
      inputGateModes = json_is_integer(inputs) && mask >= 0 && mask <= 255
          ? unsigned(mask) : defaultInputModes;
      auto* matrix = json_object_get(j, "modulation");
      for (int i = 0; i < modulation::routeCount; ++i) {
        auto* entry = json_array_get(matrix, i);
        modulation::Route route;
        if (json_array_size(entry) == 5) {
          auto field = [&](int j, int fallback, int low, int high) {
            auto* value = json_array_get(entry, j);
            return json_is_integer(value) ? int(std::clamp(json_integer_value(value), json_int_t(low), json_int_t(high))) : fallback;
          };
          route = {field(0, 0, 0, 7), field(1, 0, 0, modulation::TargetCount - 1),
                   field(2, 100, -100, 100), field(3, 60, 0, 127), field(4, -1, -1, 15)};
        }
        setModulationRoute(i, route);
      }
    }
    auto val = [&](const char *k) {
      auto *s = json_string_value(json_object_get(j, k));
      return std::string(s ? s : "");
    };
    if (auto *hz = json_object_get(j, "mhz"))
      clockMHz = clamp((int)json_integer_value(hz), 60, 320);
    noteHold = json_is_true(json_object_get(j, "noteHold"));
    if (!nestedEngine) {
      const auto savedSetup = val("setupPath");
      setupPath = savedSetup.size() <= 4096 && !savedSetup.empty() && savedSetup.front() == '/' &&
          system::getExtension(savedSetup) == ".efmsetup" ? savedSetup : "";
    }
    const auto pkg = val("package");
    const auto label = val("name");
    const auto hostFlash = readHostFlash(json_object_get(j, "hostFlash"));
    const bool choral = pkg.empty() && label == choralHostName && val("flash").empty();
    const bool migratePresets = !json_is_true(json_object_get(j,"userPresetLibraryReady"));
    const int slot = nestedEngine ? 1 : 0;
    if (choral && preparedHosts) {
      installCore(label, {}, CorePtr(nullptr, fm_free), false, {}, {}, std::move((*preparedHosts)[slot]));
    } else if (choral) {
      load(label, {}, {}, false, hostFlash);
    } else if (prepared && !pkg.empty()) {
      installCore(val("name"), string::fromBase64(pkg), std::move((*prepared)[nestedEngine ? 1 : 0]), migratePresets && !val("flash").empty(), string::fromBase64(val("flash")), hostFlash);
    } else if (prepared || (pkg.empty() && label.empty() && json_is_string(json_object_get(j,"package")))) {
      clearEngine();
    } else if (!pkg.empty() && pkg.size() < 45 * 1024 * 1024) {
      load(val("name"), string::fromBase64(pkg), string::fromBase64(val("flash")), migratePresets, hostFlash);
    }
    auto restore = [&](const char *n, int i, std::atomic<int> &dst, int max) {
      auto *v = json_array_get(json_object_get(j, n), i);
      if (json_is_integer(v))
        dst = clamp((int)json_integer_value(v), 0, max);
    };
    for (int i = 0; i < 4; i++)
      restore("routes", i, routes[i], 2);
    for (int i = 0; i < 2; i++)
      restore("keys", i, keys[i], 13);
    const bool explicitDefaults = json_is_true(json_object_get(j, "shortcutMappings"));
    const int legacyDefaults[] = {4, 5, 6};
    for (int i = 2; i < 5; ++i) {
      auto *v = json_array_get(json_object_get(j, "keys"), i);
      int key = json_is_integer(v) ? clamp(int(json_integer_value(v)), -1, 13) : -1;
      keys[i] = !explicitDefaults && key == legacyDefaults[i - 2] ? -1 : key;
    }
    fifth =
        clamp((int)json_integer_value(json_object_get(j, "navigation")), 0, 2);
    for (int i = 0; i < 4; i++)
      restore("cvRouting", i, cvRoute[i], 4);
    directory = val("directory");
    restoreFactoryBrowser = json_is_true(json_object_get(j, "factoryBrowser"));
    {
      std::lock_guard<std::mutex> lock(guard);
      bank.clear();
      const char *key;
      json_t *entry;
      auto *entries = json_object_get(j, "engineBank");
      if (json_is_object(entries)) {
        json_object_foreach(entries, key, entry) {
          auto *bytes = json_object_get(entry, "bytes");
          if (!bytes && firstSlot && json_is_true(json_object_get(entry,"sameFirmwareAsA"))) {
            auto* source = json_object_get(json_object_get(firstSlot,"engineBank"),key);
            bytes = json_is_true(json_object_get(source,"active"))
                ? json_object_get(firstSlot,"package") : json_object_get(source,"bytes");
          }
          if (json_is_true(json_object_get(entry, "active")) &&
              val("bankKey") == key && (!package.empty() || choral))
            bank[key].bytes = package;
          else if (!json_is_string(bytes) ||
                   json_string_length(bytes) > 45 * 1024 * 1024)
            continue;
          else
            bank[key].bytes = string::fromBase64(json_string_value(bytes));
          bank[key].contentHash = firmwareHash(bank[key].bytes);
          bank[key].profile = native_browser::identify(bank[key].bytes);
          bank[key].userPresetsReady = json_is_true(json_object_get(entry,"userPresetLibraryReady"));
          auto *ch = json_object_get(entry, "channel");
          if (json_is_integer(ch))
            bank[key].midiChannel = clamp((int)json_integer_value(ch), -1, 15);
          auto *flash = json_object_get(entry, "flash");
          if (json_is_string(flash) &&
              json_string_length(flash) <= 45 * 1024 * 1024)
            bank[key].flash = string::fromBase64(json_string_value(flash));
          bank[key].hostFlash = readHostFlash(json_object_get(entry, "hostFlash"));
          const auto *hostPreset = json_object_get(entry, "hostPreset");
          if (json_is_integer(hostPreset) && json_integer_value(hostPreset) >= 0 && json_integer_value(hostPreset) < 16384)
            bank[key].hostPreset = int(json_integer_value(hostPreset));
        }
      }
      auto keyName = val("bankKey");
      if (bank.count(keyName) && bank.at(keyName).bytes == package)
        bankKey = keyName;
    }
    // Older patches serialized the entire browser cache. Identify only exact shipped
    // files so custom imports with a matching name survive their first resave.
    if (!restoreFactoryBrowser && pluginInstance && json_object_size(json_object_get(j,"engineBank")) > 0) {
      const auto dir = asset::plugin(pluginInstance, "Firmwares");
      if (system::isDirectory(dir)) for (const auto& path : system::getEntries(dir)) {
        if (string::lowercase(system::getExtension(path)) != ".fwsc") continue;
        const auto key = system::getStem(path);
        const auto bytes = readBytes(path);
        std::lock_guard<std::mutex> lock(guard);
        auto entry = bank.find(key);
        if (entry != bank.end() && !bytes.empty() && entry->second.bytes == bytes)
          entry->second.factoryBrowserEntry = true;
      }
    }
    if (auto *in = json_object_get(j, "midiIn"))
      midiInput.fromJson(in);
    clipperProfile = int(std::clamp(json_integer_value(json_object_get(j, "clipperEncoderProfile")),
        json_int_t(FirmwareCC), json_int_t(ClipperWaveHome)));
    if (auto *out = json_object_get(j, "midiThru"))
      midiOutput.fromJson(out);
    channel =
        clamp((int)json_integer_value(json_object_get(j, "channel")), 0, 15);
    followBubbaTrack = json_is_true(json_object_get(j, "followBubbaTrack"));
    auto *follow = json_object_get(j, "followSloopBrowser");
    followSloopBrowser = json_is_boolean(follow) ? json_is_true(follow) : channel == 0;
    auto *drumChannel = json_object_get(j, "sloopBrowserChannel");
    sloopBrowserChannel = sloopLoaded && json_is_integer(drumChannel)
      ? clamp(int(json_integer_value(drumChannel)), -2, 15) : -2;
    auto* explicitLanes = nestedEngine ? nullptr : json_object_get(j, "pitchGate");
    explicitPitchRouting = json_is_array(explicitLanes);
    if (explicitPitchRouting)
      for (int i = 0; i < 4; ++i)
        restore("pitchGate", i, laneSlots[i], 3);
    if (auto *slots = nestedEngine ? nullptr : json_object_get(j, "slots")) {
      if (auto *bState = json_object_get(slots, "b")) {
        ensureSecondSlot()->restoreData(bState, prepared, preparedHosts, j);
        auto *lanes = json_object_get(slots, "pitchGate");
        for (int i = 0; i < 4; ++i) {
          auto *route = json_array_get(lanes, i);
          if (!explicitPitchRouting && json_is_integer(route))
            laneSlots[i] = clamp(int(json_integer_value(route)), 0, 3);
        }
        editorSlot = json_integer_value(json_object_get(slots, "editor")) == 1 ? 1 : 0;
      }
    }
    restoreEngineEdits(j, val("userPresetName"));
  }
  void restoreEngineEdits(json_t* j, const std::string& presetName) {
    if (auto* user = json_object_get(j, "userSoundSelection"); json_is_integer(user)) {
      std::lock_guard<std::mutex> lock(guard);
      const auto index = json_integer_value(user);
      if (index >= 0 && index < 128)
        requestUserSound(UserSoundJob::Load,int(index),presetName);
    } else if (auto *selection = json_object_get(j, "panelSelection")) {
      auto *id = json_array_get(selection, 0);
      auto *kind = json_array_get(selection, 1);
      if (json_is_integer(id) && json_is_integer(kind))
        restorePanelSelection(int(json_integer_value(id)), int(json_integer_value(kind)));
    }
    // Firmware pages can change on restart or preset recall. Keep serialized
    // takes quarantined until the original firmware target can be verified.
    auto *savedMotion = json_object_get(j,"knobMotion");
    std::array<knob_motion::Timeline,4> restoredMotion;
    for (unsigned i=0; i<restoredMotion.size(); ++i)
      if (auto take = knob_motion::deserialize(json_array_get(savedMotion,i)))
        restoredMotion[i] = std::move(*take);
    {
      std::lock_guard<std::mutex> lock(guard);
      invalidateMotionTarget();
      for (unsigned i=0; i<motionTracks.size(); ++i) {
        motionTracks[i].timeline = std::move(restoredMotion[i]);
        motionTracks[i].context = 0;
      }
    }
  }
  void restorePanelSelection(int slot, int action) {
    std::lock_guard<std::mutex> lock(guard);
    if ((!core && !rfmWobble) || slot < 0) return;
    invalidateMotionTarget();
    selectedUserSound = -1;
    if (nativeCatalog && nativeCatalog->fingerprint == 1958800293u) return;
    if (rfmWobble && name == ghoulHostName && action == experimental_browser::Sound) {
      // Restoring the host flash already recalls the sound and its edits.
      selectedNative = slot;
      selectedExperimentalAction = action;
      return;
    }
    if (shrub && slot < 128) {
      program = slot;
      return;
    }
    if (catalog && slot < int(catalog->entries.size())) {
      requestedSlot = slot;
      quietSlices = 0;
      return;
    }
    if (!nativeCatalog) return;
    for (const auto &group : nativeCatalog->groups) {
      for (const auto &item : group.items) {
        if (item.id != slot) continue;
        if (action == 0 && item.action == 3) {
          requestedSlot = slot;
          quietSlices = 0;
          return;
        }
        if (action != item.action) continue;
        if (action == experimental_browser::SceneRecall) {
          requestedSlot = slot;
          return;
        }
        using namespace experimental_browser;
        if (action == Program || action == Sound || action == Sample || action == Kit) {
          experimentalSelection = {action, slot, 0};
          experimentalWait = 36000;
          return;
        }
      }
    }
  }
};
struct InvisiblePort : app::PortWidget {
  InvisiblePort() { box.size = {22, 22}; }
  void draw(const DrawArgs &) override {}
};
// Use Rack's tooltip widget for controls that specify exact hover text.
struct HoverLabel {
  struct Tooltip : ui::Tooltip {
    widget::Widget* anchor = nullptr;
    void step() override {
      ui::Tooltip::step();
      box.pos = anchor->getAbsoluteOffset(anchor->box.size).round();
      box = box.nudge(parent->box.zeroPos());
    }
  };
  WeakPtr<Tooltip> tooltip;
  ~HoverLabel() { hide(); }

  void show(widget::Widget* root, widget::Widget& anchor, const std::string& name) {
    if (!settings::tooltips || !root || name.empty() || tooltip) return;
    auto* label = new Tooltip;
    label->anchor = &anchor;
    label->text = name;
    root->addChild(label);
    tooltip.set(label);
  }
  void hide() {
    if (auto* label = tooltip.get()) {
      if (label->parent) label->parent->removeChild(label);
      delete label;
      tooltip.set(nullptr);
    }
  }
};
struct NamedPort : InvisiblePort {
  HoverLabel hover;
  void showLabel() {
    if (auto* info = getPortInfo())
      hover.show(APP->scene, *this, info->getName());
  }
  void onEnter(const EnterEvent&) override { showLabel(); }
  void onLeave(const LeaveEvent&) override { hover.hide(); }
  void onDragEnter(const DragEnterEvent& event) override {
    InvisiblePort::onDragEnter(event);
    if (event.button == GLFW_MOUSE_BUTTON_LEFT && dynamic_cast<app::PortWidget*>(event.origin)) {
      destroyTooltip();
      showLabel();
    }
  }
  void onDragLeave(const DragLeaveEvent& event) override {
    hover.hide();
    InvisiblePort::onDragLeave(event);
  }
  void onDragDrop(const DragDropEvent& event) override {
    InvisiblePort::onDragDrop(event);
    if (event.button == GLFW_MOUSE_BUTTON_LEFT && event.origin == this) {
      destroyTooltip();
      showLabel();
    }
  }
};
struct StereoInputTrimSlider : ui::Slider {
  struct Trim : Quantity {
    FM1* host;
    int slot;
    Trim(FM1* h,int s):host(h),slot(s) {}
    void setValue(float value) override { host->setStereoInputTrim(slot,value); }
    float getValue() override { return host->stereoInputTrim[slot].load(); }
    float getMinValue() override { return 0.f; }
    float getMaxValue() override { return 1.f; }
    float getDefaultValue() override { return 1.f; }
    std::string getLabel() override { return slot ? "B input trim" : "A input trim"; }
    float getDisplayValue() override { return getValue()*100.f; }
    void setDisplayValue(float value) override { setValue(value/100.f); }
    std::string getUnit() override { return "%"; }
  } trim;
  StereoInputTrimSlider(FM1* host,int slot):trim(host,slot) {
    quantity=&trim;
    box.size.x=160;
  }
};
struct StereoPanSlider : ui::Slider {
  struct PanQuantity : Quantity {
    FM1* host;
    int input;
    PanQuantity(FM1* h, int i) : host(h), input(i) {}
    void setValue(float value) override { host->setStereoInputPan(input,value); }
    float getValue() override { return host->stereoInputPan[input].load(); }
    float getMinValue() override { return -1.f; }
    float getMaxValue() override { return 1.f; }
    float getDefaultValue() override { return FM1::defaultStereoInputPan(input); }
    std::string getLabel() override { return input % 2 ? "R pan" : "L pan"; }
    std::string getDisplayValueString() override {
      const int value=int(std::round(getValue()*100));
      return value==0 ? "Center" : std::to_string(std::abs(value))+"% "+(value<0?"L":"R");
    }
  } pan;
  StereoPanSlider(FM1* host,int input) : pan(host,input) {
    quantity=&pan;
    box.size = {148.f, BND_WIDGET_HEIGHT + 3.f};
    visible = !host->outputIsMono(input);
  }
  void draw(const DrawArgs& args) override {
    auto* vg = args.vg;
    auto* event = APP->event;
    const BNDwidgetState state = event->getDraggedWidget() == this ? BND_ACTIVE :
        (event->getHoveredWidget() == this ? BND_HOVER : BND_DEFAULT);
    constexpr float pad = 8.f;
    constexpr float top = 1.f;
    constexpr float height = BND_WIDGET_HEIGHT;
    bndSlider(vg, 0.f, top, box.size.x, height, BND_CORNER_NONE, state,
              (pan.getValue() + 1.f) * .5f, nullptr, nullptr);
    nvgSave(vg);
    nvgFontFaceId(vg, APP->window->uiFont->handle);
    nvgFontSize(vg, 12.f);
    const auto& theme = bndGetTheme()->sliderTheme;
    nvgFillColor(vg, state == BND_ACTIVE ? theme.textSelectedColor : theme.textColor);
    const auto label = pan.getLabel();
    const auto value = pan.getDisplayValueString();
    const float y = top + height / 2.f;
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgText(vg, pad, y, label.c_str(), nullptr);
    nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
    nvgText(vg, box.size.x - pad, y, value.c_str(), nullptr);
    nvgRestore(vg);
  }
};
struct OutputPairModeItem : ui::MenuItem {
  FM1* host;
  int jack;
  bool mono;
  OutputPairModeItem(FM1* h,int j,bool m) : host(h),jack(j),mono(m) {
    text=mono?"Dual Mono":"Stereo";
  }
  void step() override {
    rightText=host->outputIsMono(jack)==mono ? CHECKMARK_STRING : "";
    ui::MenuItem::step();
  }
  void onAction(const ActionEvent& event) override {
    host->setOutputMode(jack,mono);
    for (auto* item:parent->children)
      if (auto* pan=dynamic_cast<StereoPanSlider*>(item)) pan->visible=!mono;
    event.unconsume();
  }
};
struct OutputJack : NamedPort {
  bool pendingClick = false;
  bool nativeDrag = false;
  Vec movement;
  void openPairMenu() {
    auto* host=static_cast<FM1*>(module);
    const int first=portId & ~1;
    auto* menu=createMenu();
    menu->addChild(createMenuLabel("Outputs "+std::to_string(first+1)+" / "+std::to_string(first+2)));
    if (first < 4) {
      menu->addChild(createMenuLabel("Default: 1/2 mixes A+B until 3/4 is patched"));
      menu->addChild(createMenuLabel("Patch 1/2 for A and 3/4 for B to use separate FX"));
      menu->addChild(createMenuItem("Keep A and B on separate stereo outs", "",
        [host] { host->splitEngineOutputs(); }));
    }
    menu->addChild(new OutputPairModeItem(host,first,false));
    menu->addChild(new OutputPairModeItem(host,first,true));
    menu->addChild(new StereoPanSlider(host,first));
    menu->addChild(new StereoPanSlider(host,first+1));
  }

  void onButton(const ButtonEvent& event) override {
    if (event.button == GLFW_MOUSE_BUTTON_LEFT) {
      if (event.action == GLFW_PRESS) {
        pendingClick = module && !(event.mods & RACK_MOD_MASK);
        movement = {};
      } else if (event.action == GLFW_RELEASE && pendingClick && APP->event->getDraggedWidget() == this) {
        pendingClick = false;
        if (!(event.mods & RACK_MOD_MASK)) {
          hover.hide();
          openPairMenu();
        }
      }
    }
    NamedPort::onButton(event);
  }
  void onDragStart(const DragStartEvent& event) override {
    if (event.button != GLFW_MOUSE_BUTTON_LEFT || pendingClick) return;
    nativeDrag = true;
    NamedPort::onDragStart(event);
  }
  void onDragMove(const DragMoveEvent& event) override {
    if (!pendingClick || event.button != GLFW_MOUSE_BUTTON_LEFT) return;
    movement = movement.plus(event.mouseDelta);
    if (movement.norm() < 3.f) return;
    pendingClick = false;
    DragStartEvent start{};
    start.button = event.button;
    onDragStart(start);
    // Rack dispatched drag-enter before drag-move. Replay it for the newly created cable.
    if (auto* hovered = APP->event->getDragHoveredWidget()) {
      DragEnterEvent enter{};
      enter.button = event.button;
      enter.origin = this;
      hovered->onDragEnter(enter);
    }
  }
  void onDragDrop(const DragDropEvent& event) override {
    if (event.origin != this || nativeDrag) NamedPort::onDragDrop(event);
  }
  void onDragEnd(const DragEndEvent& event) override {
    pendingClick = false;
    if (nativeDrag) NamedPort::onDragEnd(event);
    nativeDrag = false;
  }

};
struct Push : app::Switch {
  HoverLabel hover;
  void onEnter(const EnterEvent&) override {
    if (auto* parameter = getParamQuantity())
      hover.show(APP->scene, *this, parameter->getLabel());
  }
  void onLeave(const LeaveEvent&) override { hover.hide(); }
  Push() {
    momentary = true;
    box.size = {40, 20};
  }
};
struct Dial : app::Knob {
  static constexpr auto recordHold = milliseconds(550);
  steady_clock::time_point motionPressed, motionStarted;
  FM1 *motionEngine = nullptr;
  uint64_t takeContext = 0;
  knob_motion::Timeline take;
  bool didMove = false;
  bool takeOverrun = false;
  bool wasPlaying = false;

  void armHeldMotion() {
    if (motionEngine && !didMove && motionStarted == steady_clock::time_point{} &&
        steady_clock::now() - motionPressed >= recordHold) {
      motionStarted = steady_clock::now();
      takeContext = motionEngine->beginMotionTake(index,&wasPlaying);
    }
  }
  void step() override {
    app::Knob::step();
    armHeldMotion();
  }
  void appendContextMenu(ui::Menu *menu) override {
    app::Knob::appendContextMenu(menu);
    if (!owner || index == 4) return;
    auto *engine = owner->focusedEngine();
    const int knob = index;
    menu->addChild(createMenuItem("Clear recording","",[engine,knob] {engine->clearMotion(knob);}));
  }
  FM1 *owner = nullptr;
  int index = 0;
  bool rotaryReady = false, turnedByGesture = false;
  steady_clock::time_point selectPressed;
  float previousAngle = NAN;
  float pendingRotation = 0.f;

  HoverLabel hover;

  void onEnter(const EnterEvent&) override {
    if (index == 4)
      hover.show(APP->scene,*this,FM1::setupTooltip);
  }
  void onLeave(const LeaveEvent& event) override {
    hover.hide();
    app::Knob::onLeave(event);
  }

  static bool rotaryMode() {
    return settings::knobMode == settings::KNOB_MODE_ROTARY_ABSOLUTE ||
           settings::knobMode == settings::KNOB_MODE_ROTARY_RELATIVE;
  }
  void onDragStart(const DragStartEvent &e) override {
    rotaryReady = turnedByGesture = false;
    previousAngle = NAN;
    pendingRotation = 0.f;
    if (index == 4 && e.button == GLFW_MOUSE_BUTTON_LEFT) {
      selectPressed = steady_clock::now();
    }
    if (index < 4 && owner && e.button == GLFW_MOUSE_BUTTON_LEFT) {
      motionEngine = owner->focusedEngine();
      motionPressed = steady_clock::now();
      motionStarted = {};
      takeContext = 0;
      take = {};
      didMove = takeOverrun = wasPlaying = false;
    }
    app::Knob::onDragStart(e);
  }
  void onDragEnd(const DragEndEvent &e) override {
    if (motionEngine && e.button == GLFW_MOUSE_BUTTON_LEFT) {
      if (takeContext) {
        const auto elapsed = duration_cast<milliseconds>(steady_clock::now()-motionStarted).count();
        if (!takeOverrun && take.finish(static_cast<uint32_t>(elapsed)))
          motionEngine->replaceMotionTake(index,takeContext,std::move(take));
        else if (wasPlaying)
          motionEngine->resumeAbortedTake(index,takeContext);
      } else if (!didMove && motionStarted == steady_clock::time_point{} &&
                 steady_clock::now()-motionPressed < recordHold) {
        motionEngine->toggleMotion(index);
      }
      motionEngine = nullptr;
      takeContext = 0;
    }
    app::Knob::onDragEnd(e);
  }
  void onDragLeave(const DragLeaveEvent &e) override {
    if (rotaryMode()) {
      if (e.origin == this) rotaryReady = true;
      app::ParamWidget::onDragLeave(e);
    } else app::Knob::onDragLeave(e);
  }
  void onDragMove(const DragMoveEvent &e) override {
    armHeldMotion();
    if (motionEngine && e.button == GLFW_MOUSE_BUTTON_LEFT && !didMove &&
        e.mouseDelta.norm() > 0.f) {
      didMove = true;
      if (!takeContext) motionEngine->pauseMotion(index);
    }
    auto *quantity = getParamQuantity();
    const float before = quantity ? quantity->getValue() : 0.f;
    // Rack's rotary mode does not apply the speed field to an unbounded knob.
    // Keep its gesture lifecycle and history while accumulating relative angles.
    if (e.button == GLFW_MOUSE_BUTTON_LEFT && rotaryMode() && rotaryReady && quantity) {
      const auto offset = APP->scene->mousePos.minus(getAbsoluteOffset(box.size.div(2)));
      const float angle = offset.arg();
      if (std::isfinite(previousAngle)) {
        const float turn = 2.f * float(M_PI);
        const int mods = APP->window->getMods() & RACK_MOD_MASK;
        const float sensitivity = mods == RACK_MOD_CTRL ? .1f : mods == GLFW_MOD_SHIFT ? 4.f :
                                  mods == (RACK_MOD_CTRL | GLFW_MOD_SHIFT) ? .01f : 1.f;
        pendingRotation += std::remainder(angle - previousAngle, turn) * speed * sensitivity / turn;
        const float detents = std::trunc(pendingRotation);
        pendingRotation -= detents;
        if (detents != 0.f) quantity->setValue(before + detents);
      }
      previousAngle = angle;
    }
    app::Knob::onDragMove(e);
    if (takeContext && quantity && !takeOverrun) {
      if (owner->focusedEngine()!=motionEngine) takeOverrun = true;
      else {
        const auto elapsed = duration_cast<milliseconds>(steady_clock::now()-motionStarted).count();
        const int delta = EncoderQuantity::difference(EncoderQuantity::position(quantity->getValue()),
                                                     EncoderQuantity::position(before));
        takeOverrun = !take.add(static_cast<uint32_t>(elapsed),delta);
      }
    }
    if ((quantity && quantity->getValue() != before) ||
        (index == 4 && e.button == GLFW_MOUSE_BUTTON_LEFT && e.mouseDelta.norm() > 0.f))
      turnedByGesture = true;
  }
  void onAction(const ActionEvent &) override {
    if (!owner || index != 4)
      return;
    const auto pressed = std::exchange(selectPressed, {});
    if (pressed == steady_clock::time_point{} || turnedByGesture)
      return;
    if (steady_clock::now() - pressed >= milliseconds(550)) {
      if (owner->slotChooser)
        owner->slotChooser = false;
      else
        owner->openSlotChooser();
      return;
    }
    owner->openSetupsMenu();
  }
  Dial() {
    box.size = {49, 49};
    snap = true;
    smooth = false;
    // Rack drops the range multiplier for an unbounded knob.
    speed = 256.f;
  }
  void draw(const DrawArgs &d) override {
    auto *q = getParamQuantity();
    const int motion = owner && index < 4 ? owner->focusedEngine()->motionTracks[index].displayOffset.load() : 0;
    const float angle = q ? ((EncoderQuantity::position(q->getValue()) + motion) % 64) * (float(M_PI) / 32.f) : 0.f;
    float x = box.size.x / 2, y = box.size.y / 2;
    const bool recording = takeContext && !takeOverrun;
    const bool looping = owner && index < 4 &&
      (owner->focusedEngine()->playingMotion.load(std::memory_order_relaxed) & (1u << index));
    if (recording || looping) {
      nvgBeginPath(d.vg);
      nvgCircle(d.vg,x,y,23.5f);
      nvgStrokeWidth(d.vg,3.2f);
      nvgStrokeColor(d.vg,nvgRGB(5,8,12));
      nvgStroke(d.vg);
      nvgStrokeWidth(d.vg,1.8f);
      nvgStrokeColor(d.vg,recording ? nvgRGB(255,62,76) : nvgRGB(66,158,255));
      nvgStroke(d.vg);
    }
    nvgBeginPath(d.vg);
    nvgMoveTo(d.vg, x + std::sin(angle) * 9, y - std::cos(angle) * 9);
    nvgLineTo(d.vg, x + std::sin(angle) * 19, y - std::cos(angle) * 19);
    nvgStrokeWidth(d.vg, 2);
    nvgStrokeColor(d.vg, nvgRGB(235, 240, 240));
    nvgStroke(d.vg);
  }
};
struct Face : widget::Widget {
  std::shared_ptr<window::Image> art;
  void onContextDestroy(const ContextDestroyEvent& event) override {
    // Rack destroys its NanoVG context before deleting the module widgets.
    art.reset();
    widget::Widget::onContextDestroy(event);
  }
  void draw(const DrawArgs &d) override {
    if (!art)
      art = APP->window->loadImage(
          asset::plugin(pluginInstance, "res/panel.png"));
    if (art) {
      nvgBeginPath(d.vg);
      nvgRect(d.vg, 0, 0, box.size.x, box.size.y);
      nvgFillPaint(d.vg, nvgImagePattern(d.vg, 0, 0, box.size.x, box.size.y, 0,
                                         art->handle, 1));
      nvgFill(d.vg);
    }


  }
};
struct Zone : widget::OpaqueWidget {
  std::function<void()> action;
  std::string name;
  HoverLabel hover;
  void onEnter(const EnterEvent&) override { hover.show(APP->scene, *this, name); }
  void onLeave(const LeaveEvent&) override { hover.hide(); }
  void onButton(const ButtonEvent &e) override {
    if (e.button == GLFW_MOUSE_BUTTON_LEFT && e.action == GLFW_PRESS) {
      action();
      e.consume(this);
    }
  }
};
// Labels are supplied by the user installation. They are never saved in a patch.
using LocalPresetLabels = std::array<std::string, 100>;
static LocalPresetLabels readLocalPresetLabels(const std::string& path) {
  LocalPresetLabels names;
  std::ifstream input(path, std::ios::binary | std::ios::ate);
  const auto length = input.tellg();
  if (length < 1 || length > 8192) return names;
  std::string raw(size_t(length), '\0');
  input.seekg(0);
  if (!input.read(raw.data(), length)) return names;
  json_t* array = json_loadb(raw.data(), raw.size(), JSON_DECODE_ANY, nullptr);
  if (json_is_array(array) && json_array_size(array) == names.size()) {
    for (size_t i = 0; i < names.size(); ++i) {
      auto* value = json_array_get(array, i);
      const size_t size = json_string_length(value);
      if (size > 0 && size <= 48)
        names[i] = std::string(json_string_value(value), size);
    }
  }
  json_decref(array);
  return names;
}
static std::string numberedPresetLabel(int slot, const LocalPresetLabels& names) {
  const std::string fallback = slot < int(names.size()) ? "Preset" : "User";
  const bool named = slot >= 0 && slot < int(names.size()) && !names[slot].empty();
  return std::to_string(slot + 1) + " " + (named ? names[slot] : fallback);
}

static std::string modulationDepthValue(int depth) {
  return depth < 0 ? "−" + std::to_string(-depth) : std::to_string(depth);
}

struct ModulationQuantity : Quantity {
  FM1* host;
  int index;
  bool note;
  bool showLabel = true;
  ModulationQuantity(FM1* host, int index, bool note) : host(host), index(index), note(note) {}
  void setValue(float value) override {
    if (!std::isfinite(value)) return;
    auto route = host->modulationRoute(index);
    const int rounded = int(std::lround(clamp(value, getMinValue(), getMaxValue())));
    if (note) route.note = rounded;
    else route.depth = rounded;
    host->setModulationRoute(index, route);
  }
  float getValue() override {
    const auto route = host->modulationRoute(index);
    return note ? route.note : route.depth;
  }
  float getMinValue() override { return note ? 0.f : -100.f; }
  float getMaxValue() override { return note ? 127.f : 100.f; }
  float getDefaultValue() override { return note ? 60.f : 100.f; }
  std::string getLabel() override { return !showLabel ? "" : note ? "MIDI note" : "Depth"; }
  std::string getDisplayValueString() override {
    return note ? Quantity::getDisplayValueString() : modulationDepthValue(int(getValue()));
  }
  std::string getUnit() override { return note ? "" : "%"; }
  std::string getString() override {
    return showLabel ? Quantity::getString() : getDisplayValueString() + getUnit();
  }
};
struct ModulationSlider : ui::Slider {
  ModulationQuantity control;
  ModulationSlider(FM1* host, int index, bool note) : control(host, index, note) {
    quantity = &control;
    box.size = {220.f, 20.f};
  }
};

struct AmountScale : ui::MenuEntry {
  AmountScale() { box.size = {156.f, 19.f}; }
  void draw(const DrawArgs& args) override {
    auto* vg = args.vg;
    nvgSave(vg);
    nvgFontFaceId(vg, APP->window->uiFont->handle);
    nvgFontSize(vg, 11.f);
    nvgFillColor(vg, nvgRGB(210, 216, 219));
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    nvgText(vg, 7.f, 8.f, "−100%", nullptr);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgText(vg, box.size.x / 2.f, 8.f, "0", nullptr);
    nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_MIDDLE);
    nvgText(vg, box.size.x - 7.f, 8.f, "100%", nullptr);
    nvgRestore(vg);
  }
};

static void openModulationAmount(FM1* host, int index) {
  auto* menu = createMenu();
  menu->addChild(createMenuLabel("Amount"));
  auto* slider = new ModulationSlider(host, index, false);
  slider->box.size.x = 156.f;
  slider->control.showLabel = false;
  menu->addChild(slider);
  menu->addChild(new AmountScale);
}

static void appendModulationSources(ui::Menu* menu, FM1* host, int i) {
  for (int source = 0; source < modulation::sourceCount; ++source)
    menu->addChild(createCheckMenuItem(host->inputModeLabel(source), "",
      [host, i, source] { return host->modulationRoute(i).source == source; },
      [host, i, source] {
        auto r = host->modulationRoute(i);
        r.source = source;
        host->setModulationRoute(i, r);
      }));
}

static void appendModulationDestinations(ui::Menu* menu, FM1* host, int i) {
  for (int target = 0; target < modulation::TargetCount; ++target)
    menu->addChild(createCheckMenuItem(modulation::targets[target], "",
      [host, i, target] { return host->modulationRoute(i).target == target; },
      [host, i, target] {
        auto r = host->modulationRoute(i);
        r.target = target;
        host->setModulationRoute(i, r);
      }));
}

static bool isModulationNote(const modulation::Route& route) {
  return route.target == modulation::NoteA || route.target == modulation::NoteB;
}

static void appendModulationNoteControls(ui::Menu* row, FM1* host, int i) {
  const auto route = host->modulationRoute(i);
  row->addChild(new ModulationSlider(host, i, true));
  auto* slot = route.target == modulation::NoteA ? host : host->secondSlot.load();
  if (slot) {
    std::lock_guard<std::mutex> lock(slot->guard);
    if (slot->nativeCatalog && slot->nativeCatalog->fingerprint == experimental_browser::Zp12)
      row->addChild(createMenuLabel("ZP12 pads respond to MIDI notes 36–67"));
    else if (slot->sloopLoaded)
      row->addChild(createMenuLabel("Use the selected or configured track channel"));
    else
      row->addChild(createMenuLabel("Note ranges depend on the loaded firmware"));
  } else {
    row->addChild(createMenuLabel("Load an engine in slot B to play this route"));
  }
  row->addChild(createSubmenuItem("Channel", "", [host, i](ui::Menu* options) {
    for (int channel = -1; channel < 16; ++channel) {
      const auto label = channel < 0 ? "Follow slot pitch/gate channel" : std::to_string(channel + 1);
      options->addChild(createCheckMenuItem(label, "",
        [host, i, channel] { return host->modulationRoute(i).channel == channel; },
        [host, i, channel] {
          auto r = host->modulationRoute(i);
          r.channel = channel;
          host->setModulationRoute(i, r);
        }));
    }
  }));
}

static void appendModulationRouteMenu(ui::Menu* row, FM1* host, int i) {
  row->addChild(createSubmenuItem("Source", "", [host, i](ui::Menu* options) {
    appendModulationSources(options, host, i);
  }));
  row->addChild(createSubmenuItem("Destination", "", [host, i](ui::Menu* options) {
    appendModulationDestinations(options, host, i);
  }));
  if (isModulationNote(host->modulationRoute(i)))
    appendModulationNoteControls(row, host, i);
  else
    row->addChild(new ModulationSlider(host, i, false));
}

static void appendModulationMenu(ui::Menu* menu, FM1* host) {
  menu->addChild(createMenuLabel("CV: ±10 V full scale · Gate: high/low"));
  for (int i = 0; i < modulation::routeCount; ++i) {
    const auto route = host->modulationRoute(i);
    const auto title = std::to_string(i + 1) + "   " +
        (route.target == modulation::Off ? std::string("Off") :
         host->inputModeLabel(route.source) + " → " + modulation::targets[route.target]);
    menu->addChild(createSubmenuItem(title, "", [host, i](ui::Menu* row) {
      appendModulationRouteMenu(row, host, i);
    }));
  }
}

struct UnloadEngineAction : history::ModuleAction {
  int slot;
  json_t* state;
  UnloadEngineAction(FM1& host, int index, FM1& engine) : slot(index), state(engine.saveState(true, nullptr, true)) {
    moduleId = host.id;
    name = slot ? "unload engine B" : "unload engine A";
  }
  ~UnloadEngineAction() override { json_decref(state); }
  FM1* target() const {
    auto* host = dynamic_cast<FM1*>(APP->engine->getModule(moduleId));
    return host && slot ? host->secondSlot.load() : host;
  }
  void undo() override {
    auto* engine = target();
    if (!engine) return;
    auto field = [&](const char* key) -> std::string {
      const char* value = json_string_value(json_object_get(state,key));
      return value ? value : "";
    };
    if (engine->load(field("name"), string::fromBase64(field("package")), string::fromBase64(field("flash")),
                     !json_is_true(json_object_get(state,"userPresetLibraryReady")), FM1::readHostFlash(json_object_get(state,"hostFlash")))) {
      {
        std::lock_guard<std::mutex> lock(engine->guard);
        engine->bankKey = field("bankKey");
      }
      engine->restoreEngineEdits(state, field("userPresetName"));
    }
  }
  void redo() override { if (auto* engine = target()) engine->clearEngine(true); }
};

struct Screen : widget::OpaqueWidget {
  FM1 *m = nullptr;
  FM1 *slotHost = nullptr;
  std::vector<unsigned char> pixels =
      std::vector<unsigned char>(240 * 240 * 4, 255);
  int image = -1;
  std::array<int, 2> overviewImages{{-1, -1}};
  std::array<std::string,2> overviewNames{{"Empty","Empty"}};
  steady_clock::time_point overviewUpdate;
  std::shared_ptr<window::Font> overviewCaptionFont;
  std::shared_ptr<window::Image> browserDisplay;
  int overviewDrag = -1;
  steady_clock::time_point mixPressed, mixStarted;
  float mixPressTravel = 0.f;
  bool mixMoved=false, mixWasPlaying=false, mixOverrun=false;
  knob_motion::Timeline mixTake;
  int mixPosition() const {
    auto *q = slotHost->getParamQuantity(overviewDrag);
    return int(std::lround(4096.f * q->getScaledValue()));
  }
  void armMix() {
    if (overviewDrag < 0 || mixMoved || mixStarted != steady_clock::time_point{} ||
        steady_clock::now()-mixPressed < milliseconds(550)) return;
    mixStarted = steady_clock::now();
    mixTake.endpoint = mixPosition();
    mixTake.points.push_back({0,mixTake.endpoint});
  }
  NVGcolor mixColor(int id, NVGcolor normal) const {
    if (overviewDrag==id && mixStarted!=steady_clock::time_point{}) return nvgRGB(250,65,55);
    if (slotHost->mixPlaying.load() & FM1::mixBit(id)) return nvgRGB(115,240,145);
    return normal;
  }
  int routingAmountDrag = -1;
  float routingDragDepth = 0.f;
  float routingAmountMotion = 0.f;
  bool routingAmountScrubbed = false;
  uint32_t paintedBaudFx = 0;
  int paintedAprilHome = -1;
  uint16_t paintedFeluccaFx = 0, dragFeluccaFx = 0;
  uint8_t paintedFeluccaLayout = 0, dragKnob = 0;
  uint8_t dragLayout = 0, dragStrip = 0;
  bool dragHorizontal = false;
  unsigned dragGeneration = 0;
  float dragRemainder = 0.f;
  bool draggingFeluccaFx = false;
  bool feluccaEntryArmed = false;
  uint16_t lastFeluccaClickTrack = 0;
  uint8_t lastFeluccaClickKnob = 0;
  unsigned lastFeluccaClickGeneration = 0;
  unsigned paintedGeneration = 0;
  NVGcontext *context = nullptr;
  steady_clock::time_point update;
  void releaseImages() {
    if (context) {
      if (image >= 0) nvgDeleteImage(context,image);
      for (int id : overviewImages)
        if (id >= 0) nvgDeleteImage(context,id);
    }
    image = -1;
    overviewImages.fill(-1);
    overviewCaptionFont.reset();
    browserDisplay.reset();
    context = nullptr;
    update = {};
    overviewUpdate = {};
  }
  void onContextDestroy(const ContextDestroyEvent& event) override {
    releaseImages();
    widget::OpaqueWidget::onContextDestroy(event);
  }
  ~Screen() {
    if (APP && APP->window) releaseImages();
  }
  void onButton(const ButtonEvent &e) override;
  bool armMixerSlider(float x, float y) {
    if (paintedFeluccaLayout >= 91 && paintedFeluccaLayout <= 94) {
      const float panY = paintedFeluccaLayout >= 93 ? 110.f : 130.f;
      for (int track = 0; track < (paintedFeluccaLayout % 2 ? 4 : 2); ++track) {
        const float left = 8.f + 56.f * track;
        if (x >= left + 4.f && x <= left + 48.f && std::abs(y - 95.f) <= 3.f)
          return beginMixerDrag(track, 0, true);
        if (x < left + 15.f || x > left + 48.f) continue;
        if (std::abs(y - panY) <= 3.f) return beginMixerDrag(track, 1, true);
        if (std::abs(y - panY - 9.f) <= 3.f) return beginMixerDrag(track, 2, true);
      }
      return false;
    }
    if (paintedFeluccaLayout >= 95 && paintedFeluccaLayout <= 98) {
      if (x < 72.f || x > 172.f) return false;
      const int first = paintedFeluccaLayout % 2 ? 0 : 4;
      const float rowHeight = paintedFeluccaLayout >= 97 ? 9.f : 11.f;
      for (int i = 0; i < 4; ++i)
        if (std::abs(y - (57.5f + rowHeight * (first+i))) <= 3.f)
          return beginMixerDrag(i, 0, true);
      return false;
    }
    if (paintedFeluccaLayout == 90) {
      if (x < 5.f || x > 230.f) return false;
      for (int row = 0; row < 5; ++row)
        if (std::abs(y - (74.f + 40.f * row)) <= 3.f)
          return beginMixerDrag(row, 0, true);
      return false;
    }
    if (paintedFeluccaLayout == 49) {
      if (x < 9.f || x > 111.f) return false;
      for (int row = 0; row < 6; ++row)
        if (std::abs(y - (64.f + 30.f * row)) <= 3.f)
          return beginMixerDrag(row, 0, true);
      return false;
    }
    if (paintedFeluccaLayout == 99) {
      if (x < 200.f || x > 226.f) return false;
      for (int row = 0; row < 6; ++row)
        if (std::abs(y - (38.f + 16.f * row)) <= 2.f)
          return beginMixerDrag(row, 0, true);
      return false;
    }
    if (paintedFeluccaLayout == 48) {
      if (std::abs(y - 183.f) > 3.f) return false;
      for (int track = 0; track < 6; ++track) {
        const float left = 8.f + 39.f * track;
        if (x >= left && x <= left + 28.f) return beginMixerDrag(track, 0, true);
      }
      return false;
    }
    if (paintedFeluccaLayout >= 43 && paintedFeluccaLayout <= 46) {
      if (y < 94.f || y > 202.f) return false;
      for (int slot = 0; slot < 4; ++slot) {
        const float left = 6.f + 58.f * slot;
        if (x >= left + 3.f && x <= left + 50.f) return beginMixerDrag(slot, 0, false);
      }
      return false;
    }
    if (paintedFeluccaLayout == 41 || paintedFeluccaLayout == 42 || paintedFeluccaLayout == 47) {
      if (std::abs(y - 177.f) > 4.f) return false;
      for (int track = 0; track < 4; ++track) {
        const float left = 8.f + 59.f * track;
        if (x >= left && x <= left + 47.f) return beginMixerDrag(track, 0, true);
      }
      return false;
    }
    if (paintedFeluccaLayout == 39 || paintedFeluccaLayout == 40) {
      if (y < 104.f || y > 188.f) return false;
      if (x >= 9.f && x <= 25.f) return beginMixerDrag(0, 0, false);
      if (paintedFeluccaLayout == 39 && x >= 189.f && x <= 205.f)
        return beginMixerDrag(1, 0, false);
      return false;
    }
    if (paintedFeluccaLayout >= 34 && paintedFeluccaLayout <= 38) {
      const bool tracks = paintedFeluccaLayout == 35 || paintedFeluccaLayout == 36;
      const bool mixer = paintedFeluccaLayout >= 37;
      if (tracks || mixer) {
        const bool kit = paintedFeluccaLayout == 36 || paintedFeluccaLayout == 38;
        for (int track = 0; track < (kit ? 4 : 6); ++track) {
          if (tracks && x >= 37.f && x <= 187.f &&
              std::abs(y - (67.f + 28.f * track)) <= 3.f)
            return beginMixerDrag(track, 0, true);
          const float left = 16.f + (kit ? 52.f : 36.f) * track;
          if (!mixer || x < left || x > left + 23.f) continue;
          if (x <= left + 15.f && y >= 75.f && y <= 117.f)
            return beginMixerDrag(track, 0, false);
          for (int send = 0; send < 3; ++send)
            if (std::abs(y - (123.f + 6.f * send)) <= 2.f)
              return beginMixerDrag(track, send + 1, true);
        }
      }
      if (!tracks) {
        for (int slot = 0; slot < 4; ++slot) {
          const float left = 8.f + 116.f * (slot % 2);
          const float rail = 182.f + 36.f * (slot / 2);
          if (x >= left + 43.f && x <= left + 103.f && std::abs(y - rail) <= 5.f)
            return beginMixerDrag(slot, mixer ? 4 : 0, true);
        }
      }
      return false;
    }
    if (paintedFeluccaLayout == 32) {
      if (y < 63.f || y > 104.f) return false;
      for (int source = 0; source < 5; ++source)
        if (std::abs(x - (21.f + 41.f * source)) <= 11.f)
          return beginMixerDrag(source, 0, false);
      return false;
    }
    if (paintedFeluccaLayout == 18 || paintedFeluccaLayout == 19) {
      if (y >= 64.f && y <= 102.f) {
        for (int track = 0; track < 4; ++track) {
          const float left = 4.f + 29.f * track;
          if (x >= left && x <= left + 25.f) return beginMixerDrag(track, 0, false);
        }
      }
      if (x >= 129.f && x <= 232.f && std::abs(y - 93.5f) <= 4.f)
        return beginMixerDrag(4, 0, true);
      if (std::abs(y - 214.5f) <= 4.f) {
        if (x >= 8.f && x <= 111.f) return beginMixerDrag(5, 0, true);
        if (x >= 129.f && x <= 232.f) return beginMixerDrag(6, 0, true);
      }
      return false;
    }
    if (paintedFeluccaLayout == 17) {
      if (x < 203.f || x > 237.f) return false;
      for (int row = 0; row < 8; ++row)
        if (std::abs(y - (71.f + 14.f * row)) <= 5.f)
          return beginMixerDrag(row, 0, true);
      return false;
    }
    if (paintedFeluccaLayout >= 179) {
      const bool home = paintedFeluccaLayout == 179;
      for (int rail = 0; rail < 4; ++rail) {
        const float start = home ? 40.f + (rail % 2) * 120.f : 32.f;
        const float center = home ? 154.f + (rail / 2) * 16.f : 61.f + rail * 36.f;
        const float length = home ? 74.f : 202.f;
        if (x >= start && x <= start + length && std::abs(y - center) <= 4.f)
          return beginMixerDrag(rail, 0, true);
      }
      return false;
    }
    if (paintedFeluccaLayout >= 160) {
      if (x < 29.f || x > 232.f) return false;
      for (int rail = 0; rail < 4; ++rail)
        if (std::abs(y - (122.f + 36.f * rail)) <= 4.f)
          return beginMixerDrag(rail, 0, true);
      return false;
    }
    if (paintedFeluccaLayout == 16) {
      if (x < 79.f || x > 220.f) return false;
      const int centers[] = {56, 140, 162};
      for (int rail = 0; rail < 3; ++rail)
        if (std::abs(y - centers[rail]) <= 6.f)
          return beginMixerDrag(rail, 0, true);
      return false;
    }
    if (paintedFeluccaLayout >= 152 && paintedFeluccaLayout <= 155) {
      if (x < 30.f || x > 188.f) return false;
      for (int row = 0; row < 4; ++row)
        if (std::abs(y - (68.f + 50.f * row)) <= 4.f)
          return beginMixerDrag(row, 0, true);
      return false;
    }
    if (paintedFeluccaLayout >= 140) {
      const bool laneMix = paintedFeluccaLayout >= 146;
      for (int lane = 0; lane < 8; ++lane) {
        const float offset = x - (17.f + 29.f * lane);
        if (std::abs(offset) > 11.f) continue;
        if (laneMix && y >= 162.f && y <= 172.f) return beginMixerDrag(lane, 1, true);
        if (y >= 99.f && y <= (laneMix ? 158.f : 179.f))
          return beginMixerDrag(lane, 0, false);
        break;
      }
      return false;
    }
    if (paintedFeluccaLayout >= 130) {
      if (x < 29.f || x > 191.f) return false;
      for (int row = 0; row < 4; ++row)
        if (std::abs(y - (112.f + 39.f * row)) <= 5.f)
          return beginMixerDrag(row, 0, true);
      return false;
    }
    if (paintedFeluccaLayout == 15) {
      if (x < 46.f || x > 169.f) return false;
      for (int strip = 0; strip < 4; ++strip)
        if (std::abs(y - (61.f + 44.f * strip)) <= 4.f)
          return beginMixerDrag(strip, 0, true);
      return false;
    }
    if (paintedFeluccaLayout >= 100) {
      const int count = paintedFeluccaLayout < 110 ? 4 : 2;
      if (x < 4.f || x > 236.f) return false;
      for (int strip = 0; strip < count; ++strip) {
        if (std::abs(y - (87.f + 32.f * strip)) <= 6.f)
          return beginMixerDrag(strip, 0, true);
      }
      return false;
    }
    if (paintedFeluccaLayout == 14) {
      const int strip = int(x) / 34;
      const float column = x - strip * 34;
      if (x < 0.f || strip > 6) return false;
      if (strip < 6 && y >= 167.f && y <= 178.f && column >= 1.f && column <= 33.f)
        return beginMixerDrag(strip, 1, true);
      if (column < 4.f || column > 30.f) return false;
      if (strip == 6) return y >= 190.f && y <= 197.f && beginMixerDrag(strip, 3, true);
      if (y >= 36.f && y <= 165.f) return beginMixerDrag(strip, 0, false);
      if (y >= 180.f && y <= 185.f) return beginMixerDrag(strip, 2, true);
      if (y >= 187.f && y <= 192.f) return beginMixerDrag(strip, 3, true);
      return false;
    }
    static const int pollyCenters[] = {13, 36, 59, 82, 105, 128, 151, 174, 201, 224};
    const bool polly = paintedFeluccaLayout <= 7;
    const bool tone = paintedFeluccaLayout == 7;
    const bool parts = paintedFeluccaLayout == 8;
    const bool skiff = paintedFeluccaLayout == 11;
    const bool oberVave = paintedFeluccaLayout == 12;
    const bool tribe = paintedFeluccaLayout == 13;
    const bool ju08 = paintedFeluccaLayout >= 50;
    const bool fm106 = paintedFeluccaLayout >= 20 && !ju08;
    const bool fm106Seq = paintedFeluccaLayout == 31;
    const int count = ju08 ? fm_mixer_slider_columns(paintedFeluccaLayout) : (polly || tribe) ? 10 :
                      parts ? 5 : skiff ? 6 : (oberVave || fm106) ? 4 : 11;
    for (int strip = 0; strip < count; ++strip) {
      const float center = polly ? pollyCenters[strip] : parts ? 19.f + 38.f * strip :
                           skiff ? 20.f + 39.f * strip : oberVave ? 33.f + 60.f * strip :
                           fm106 ? 34.f + 58.f * strip : tribe ? 8.f + 24.f * strip :
                           ju08 ? (strip * 240 / count + (strip + 1) * 240 / count) * 0.5f :
                           13.f + 21.f * strip;
      const float offset = x - center;
      if (std::abs(offset) > (ju08 ? 16.f : (parts || fm106) ? 9.f : 8.f)) continue;
      const bool pan = !tone && !parts && !skiff && !oberVave && !fm106 && !ju08 && !tribe &&
                       (polly ? y >= 104.f && y <= 114.f : y >= 139.f && y <= 149.f);
      const bool level = polly ? y >= 41.f && y <= 99.f : skiff ? y >= 125.f && y <= 182.f :
                         oberVave ? y >= 150.f && y <= 196.f :
                         fm106 ? (fm106Seq ? y >= 200.f && y <= 222.f : y >= 91.f && y <= 129.f) :
                         tribe ? y >= 38.f && y <= 128.f : ju08 ? y >= 49.f && y <= 179.f :
                         y >= 24.f && y <= (parts ? 88.f : 120.f);
      if (!pan && !level) return false;
      if (tone && offset > -1.f && offset < 2.f) return false;
      const int knob = pan || (tone && offset >= 2.f) ? 1 : 0;
      return beginMixerDrag(strip, knob, pan);
    }
    return false;
  }
  bool beginMixerDrag(int strip, int knob, bool horizontal) {
    std::lock_guard<std::mutex> lock(m->guard);
    if (!m->core || m->generation != paintedGeneration ||
        !fm_mixer_slider_drag(m->core, paintedFeluccaLayout, paintedFeluccaFx, strip, knob, 0)) return false;
    dragFeluccaFx = paintedFeluccaFx;
    dragGeneration = paintedGeneration;
    dragLayout = paintedFeluccaLayout;
    dragStrip = strip;
    dragKnob = knob;
    dragHorizontal = horizontal;
    dragRemainder = 0.f;
    feluccaEntryArmed = false;
    return true;
  }
  bool armFeluccaSlider(Vec pos) {
    dragFeluccaFx = 0;
    const auto previousTrack = lastFeluccaClickTrack;
    lastFeluccaClickTrack = 0;
    if (!m || !paintedFeluccaFx || m->picking || infoOpen) return false;
    const float scale = 240.f / box.size.y;
    const float x = (pos.x - width()) * scale;
    const float y = pos.y * scale;
    if (paintedFeluccaLayout >= 6) return armMixerSlider(x, y);
    const bool faders = paintedFeluccaLayout == 4;
    const bool horizontal = paintedFeluccaLayout == 5;
    const float horizontalRowHeight = (paintedFeluccaFx & 0x8000) ? 18.f : 23.f;
    const float top = faders ? 102.f : paintedFeluccaLayout == 2 ? 103.f : paintedFeluccaLayout == 3 ? 80.f : 88.f;
    const float bottom = faders ? 151.f : paintedFeluccaLayout == 2 ? 194.f : paintedFeluccaLayout == 3 ? 175.f : 181.f;
    if (horizontal ? (x < 74.f || x > 229.f) : (y < top || y > bottom)) return false;
    for (int i = 0; i < 4; ++i) {
      const float center = faders ? 18.f + (4 * (paintedFeluccaFx - 1) + i) * 29.f :
                                    31.f + i * 59.f;
      if (horizontal ? std::abs(y - (59.f + horizontalRowHeight * i)) > 8.f :
                       std::abs(x - center) > 10.f) continue;
      std::lock_guard<std::mutex> lock(m->guard);
      if (!m->core || m->generation != paintedGeneration ||
          !fm_felucca_fx_drag(m->core, paintedFeluccaFx, i, 0)) return false;
      dragFeluccaFx = paintedFeluccaFx;
      feluccaEntryArmed = !faders && !horizontal && previousTrack == paintedFeluccaFx &&
        lastFeluccaClickKnob == i && lastFeluccaClickGeneration == paintedGeneration;
      lastFeluccaClickTrack = paintedFeluccaFx;
      lastFeluccaClickKnob = i;
      lastFeluccaClickGeneration = paintedGeneration;
      dragGeneration = paintedGeneration;
      dragKnob = i;
      dragLayout = paintedFeluccaLayout;
      dragHorizontal = horizontal;
      dragRemainder = 0.f;
      return true;
    }
    return false;
  }
  void onDragStart(const DragStartEvent &e) override {
    draggingFeluccaFx = dragFeluccaFx && e.button == GLFW_MOUSE_BUTTON_LEFT;
  }
  void onDragMove(const DragMoveEvent &e) override {
    if (routingAmountDrag >= 0 && e.button == GLFW_MOUSE_BUTTON_LEFT) {
      float delta = e.mouseDelta.x / getAbsoluteZoom();
      if (!std::isfinite(delta)) return;
      if (!routingAmountScrubbed) {
        routingAmountMotion += delta;
        if (std::abs(routingAmountMotion) < 2.f) return;
        routingAmountScrubbed = true;
        delta = routingAmountMotion;
      }
      auto route = slotHost->modulationRoute(routingAmountDrag);
      if (!isModulationNote(route)) {
        routingDragDepth = clamp(routingDragDepth + delta, -100.f, 100.f);
        const int depth = int(std::lround(routingDragDepth));
        if (route.depth != depth) {
          route.depth = depth;
          slotHost->setModulationRoute(routingAmountDrag, route);
        }
      }
      return;
    }
    if (overviewDrag >= 0 && slotHost && slotHost->slotChooser &&
        e.button == GLFW_MOUSE_BUTTON_LEFT) {
      auto* quantity = slotHost->getParamQuantity(overviewDrag);
      const bool crossfade = overviewDrag == FM1::CROSSFADE;
      const bool level = (overviewDrag - FM1::SLOT_MIX) % 3 == FM1::LEVEL;
      float delta = (crossfade ? e.mouseDelta.x : -e.mouseDelta.y) / getAbsoluteZoom();
      if (!std::isfinite(delta) || delta==0.f) return;
      armMix();
      if (!mixMoved && mixStarted == steady_clock::time_point{}) {
        mixPressTravel += delta;
        if (std::abs(mixPressTravel) < 4.f) return;
        delta = mixPressTravel;
      }
      mixMoved = true;
      quantity->setValue(quantity->getValue() + delta *
                           (crossfade ? 1278.f / (94.f * box.size.x) : level ? 1.5f * 535.f / (196.f * box.size.y) : 2.f / 65.f));
      if (mixStarted != steady_clock::time_point{}) {
        const auto ms = duration_cast<milliseconds>(steady_clock::now()-mixStarted).count();
        if (!mixTake.add(ms,mixPosition()-mixTake.endpoint)) mixOverrun=true;
      }
      return;
    }
    if (!draggingFeluccaFx || e.button != GLFW_MOUSE_BUTTON_LEFT || !m) return;
    const float delta = dragHorizontal ? e.mouseDelta.x : -e.mouseDelta.y;
    if (!std::isfinite(delta)) return;
    if (std::abs(delta) > 2.f) lastFeluccaClickTrack = 0;
    const float sensitivity = dragLayout == 4 || (dragHorizontal && dragLayout >= 6) ? 660.f : 360.f;
    dragRemainder += clamp(delta * sensitivity / (box.size.y * getAbsoluteZoom()), -192.f, 192.f);
    const int detents = int(dragRemainder);
    dragRemainder -= detents;
    std::lock_guard<std::mutex> lock(m->guard);
    if (!m->core || m->generation != dragGeneration || m->picking || infoOpen || m->feluccaValue.track ||
        !(dragLayout >= 6 ? fm_mixer_slider_drag(m->core, dragLayout, dragFeluccaFx, dragStrip, dragKnob, detents) :
                            fm_felucca_fx_drag(m->core, dragFeluccaFx, dragKnob, detents)))
      draggingFeluccaFx = false;
  }
  void onDragEnd(const DragEndEvent &e) override {
    if (e.button != GLFW_MOUSE_BUTTON_LEFT) return;
    if (overviewDrag >= 0) {
      armMix();
      if (mixMoved && mixStarted != steady_clock::time_point{}) {
        const auto ms = duration_cast<milliseconds>(steady_clock::now()-mixStarted).count();
        if (!mixOverrun && mixTake.points.size()>1 && mixTake.finish(ms))
          slotHost->playMix(overviewDrag,std::move(mixTake));
        else if (mixWasPlaying) slotHost->playMix(overviewDrag);
      } else if (!mixMoved && (mixStarted == steady_clock::time_point{} ? !mixWasPlaying : mixWasPlaying))
        slotHost->playMix(overviewDrag);
    }
    overviewDrag = -1;
    const int amount = std::exchange(routingAmountDrag, -1);
    if (amount >= 0 && !routingAmountScrubbed && !isModulationNote(slotHost->modulationRoute(amount)))
      openModulationAmount(slotHost, amount);
    draggingFeluccaFx = false;
    dragFeluccaFx = 0;
  }
  static int feluccaPercent(const std::string &input) {
    const auto blank = [](unsigned char c) { return std::isspace(c) != 0; };
    auto it = std::find_if_not(input.begin(), input.end(), blank);
    int value = 0;
    int digits = 0;
    while (it != input.end() && *it >= '0' && *it <= '9') {
      value = value * 10 + (*it++ - '0');
      if (++digits > 3 || value > 100) return -1;
    }
    it = std::find_if_not(it, input.end(), blank);
    if (it != input.end() && *it == '%') it = std::find_if_not(it + 1, input.end(), blank);
    return digits && it == input.end() ? value : -1;
  }
  void onDoubleClick(const DoubleClickEvent &) override {
    if (feluccaEntryArmed) promptFeluccaValue();
  }
  void promptFeluccaValue() {
    if (!dragFeluccaFx || !m || paintedFeluccaLayout >= 4) return;
    const auto track = dragFeluccaFx;
    const auto knob = dragKnob;
    const auto generation = dragGeneration;
    draggingFeluccaFx = feluccaEntryArmed = false;
    lastFeluccaClickTrack = 0;
    dragFeluccaFx = 0;
    const char *names[]{"Distortion", "Chorus", "Delay", "Reverb"};
    const auto prompt = std::string(names[knob]) + " (0–100%)";
    char *entry = osdialog_prompt(OSDIALOG_INFO, prompt.c_str(), "");
    if (!entry) return;
    const int percent = feluccaPercent(entry);
    std::free(entry);
    if (percent < 0) {
      osdialog_message(OSDIALOG_WARNING, OSDIALOG_OK, "Enter a whole percentage from 0 to 100.");
      return;
    }
    std::lock_guard<std::mutex> lock(m->guard);
    if (m->generation == generation) m->requestFeluccaValue(track, knob, percent);
  }
  bool clickFeluccaValue(Vec pos) {
    if (!m || !paintedFeluccaFx || paintedFeluccaLayout >= 4 || m->picking || infoOpen)
      return false;
    const float scale = 240.f / box.size.y;
    const float y = pos.y * scale;
    const float x = (pos.x - width()) * scale;
    if (y < 26.f || y > 72.f) return false;
    for (int slot = 0; slot < 4; ++slot) {
      if (std::abs(x - (31.f + 59.f * slot)) > 26.f) continue;
      const Vec rail{width() + (31.f + 59.f * slot) / scale, 135.f / scale};
      if (!armFeluccaSlider(rail)) return false;
      promptFeluccaValue();
      return true;
    }
    return false;
  }
  bool clickAprilHomeTab(Vec pos) {
    if (!m || paintedAprilHome < 0 || m->picking)
      return false;
    const float scale = 240.f / box.size.y;
    const float x = (pos.x - width()) * scale;
    const float y = pos.y * scale;
    if (y < 22.f || y >= 44.f)
      return false;
    const int target = x >= 6.f && x < 119.f ? 0 : x >= 121.f && x < 234.f ? 1 : -1;
    if (target < 0)
      return false;
    std::lock_guard<std::mutex> lock(m->guard);
    if (!m->core || paintedGeneration != m->generation ||
        fm_april_home_view(m->core) != paintedAprilHome)
      return false;
    if (target != paintedAprilHome) {
      m->invalidateMotionTarget();
      fm_enc(m->core, 0, target - paintedAprilHome);
    }
    return true;
  }
  bool clickBaudFx(Vec pos) {
    const float side = box.size.y;
    if (!m || m->picking || infoOpen || !paintedBaudFx || pos.x < width() ||
        pos.x >= width() + side * (238.f / 240) || pos.y < side / 6 ||
        pos.y >= side)
      return false;
    const auto row = uint8_t((pos.y * 6 / side) - 1);
    std::lock_guard<std::mutex> lock(m->guard);
    return m->core && m->generation == paintedGeneration &&
           fm_baud_fx_click(m->core, paintedBaudFx, row);
  }
  int cursor = 0, offset = 0, category = 0, presetOffset = 0,
      lastRequested = -1;
  unsigned observed = 0;
  int observedSlot = -1;
  steady_clock::time_point nextSlotCheck;
  void followNativeSlot() {
    if (!m->shrub || steady_clock::now() < nextSlotCheck)
      return;
    nextSlotCheck = steady_clock::now() + milliseconds(100);
    uint32_t stamp = 2166136261u;
    {
      std::lock_guard<std::mutex> lock(m->guard);
      for (int y = 25; y < 40; y++)
        for (int x = 5; x < 42; x++) {
          bool digit = ((m->lcd[y * 240 + x] >> 5) & 63) >= 30;
          stamp = (stamp ^ digit) * 16777619u;
        }
    }
    auto it = std::find(std::begin(slotDigits), std::end(slotDigits), stamp);
    if (it == std::end(slotDigits))
      return;
    int slot = int(it - std::begin(slotDigits));
    if (slot == observedSlot)
      return;
    observedSlot = lastRequested = slot;
    category = int(std::upper_bound(std::begin(boundaries),
                                    std::end(boundaries), slot) -
                   std::begin(boundaries)) -
               1;
    presetOffset = clamp(
        slot - boundaries[category] - rows() + 1, 0,
        std::max(0, boundaries[category + 1] - boundaries[category] - rows()));
  }
  const fm_catalog::Bank *mappedBank = nullptr;
  std::vector<std::string> bankGroups;
  std::vector<std::vector<int>> bankSlots;
  const native_browser::Profile *native = nullptr;
  bool nativeBusy = false;
  std::string slotHint, experimentalHint;
  int lastExperimentalAction = 0, experimentalGroup = -1;
  std::string nativeLabel(const native_browser::Item &item) {
    const bool baud = native && native->fingerprint == experimental_browser::Baud;
    const bool april = native && native->fingerprint == experimental_browser::April &&
                       item.action == experimental_browser::Sample;
    if (item.action != 3 && !baud && !april) return item.name;
    std::lock_guard<std::mutex> hold(m->guard);
    if (!m->core || native != m->nativeCatalog) return baud ? "Unnamed preset" : item.name;
    if (m->hasHostPresetCatalog()) return item.name;
    if (april) {
      uint8_t name[16];
      const int size = fm_april_sample_name(m->core, item.id, name);
      if (size > 0) return std::string(reinterpret_cast<const char *>(name), size);
      return size == 0 ? std::string(item.name) + " (empty)" : item.name;
    }
    if (baud) {
      uint8_t name[10];
      const size_t size = fm_baud_preset_name(m->core, item.id, name);
      return size ? std::string(reinterpret_cast<const char *>(name), size) : "Unnamed preset";
    }
    char name[16]{};
    auto status = fm_slot_access(m->core, item.id, name);
    if (native->fingerprint == 1313098800u) {
      const int slot = item.id ? item.id : 32;
      if (status == 2) return (slot < 10 ? "0" : "") + std::to_string(slot) + " (empty)";
      if (name[0]) return name;
    }
    if (status == 2) return std::string(item.name) + " (empty)";
    if (native->fingerprint == 3364944073u && name[0]) return name;
    return name[0] ? std::string(item.name) + " " + name : item.name;
  }
  int groupOffset = 0;
  void chooseNative(const native_browser::Item &item) {
    std::lock_guard<std::mutex> lock(m->guard);
    if ((!m->core && !m->rfmWobble) || !native || native != m->nativeCatalog || observed != m->generation.load()) return;

    slotHint.clear();
    m->invalidateMotionTarget();
    m->selectedUserSound = -1;
    switch (item.action) {
    case experimental_browser::SceneRecall:
      m->requestedSlot = item.id;
      break;
    case 3: {
      if (native->fingerprint == 1958800293u) {
        slotHint = "Close list. B: Layer Sound. Knob 1: engine.";
        return;
      }
      if (native->fingerprint == 352762314u && item.id >= 45 && item.id <= 47)
        slotHint = "No factory sample";
      if (m->hasHostPresetCatalog()) {
        m->requestedSlot=item.id;
        break;
      }
      char name[16]{};
      auto status = fm_slot_access(m->core,item.id,name);
      if (status >= 2) {
        slotHint = status == 2 ? "Empty slot" : "Select a synth part";
        return;
      }
      m->requestedSlot = item.id;
      m->quietSlices = 0;
      break;
    }
    case 2: m->longPanelKeys.fetch_or(1u << item.id); break;
    case 0: m->panelKeys.fetch_or(1u << item.id); break;
    case experimental_browser::Sound:
    case experimental_browser::Project:
    case experimental_browser::Kit:
    case experimental_browser::Loop:
    case experimental_browser::Pad:
    case experimental_browser::Program:
    case experimental_browser::Sample:
      if (!m->experimentalSelection.type) {
        experimentalGroup = category;
        m->experimentalSelection = {item.action, item.id, 0};
        m->experimentalWait = 36000;
        m->experimentalMessage = "";
      }
      break;
    default:
      if (m->rfmWobble && m->isAppHost(m->name))
        m->event(4, item.id == 6 ? 2 : item.id, item.action);
      else
        fm_enc(m->core, item.id, item.action);
      break;
    }
  }
  void setCatalog() {
    std::lock_guard<std::mutex> lock(m->guard);
    mappedBank = m->catalog;
    native = m->nativeCatalog;
    nativeBusy = false;
    experimentalHint.clear();
    lastExperimentalAction = 0;
    experimentalGroup = -1;
    bankGroups.clear();
    bankSlots.clear();
    groupOffset = 0;
    if (!mappedBank) return;
    for (size_t i = 0; i < mappedBank->entries.size(); ++i) {
      std::string group = mappedBank->entries[i].category;
      auto it = std::find(bankGroups.begin(), bankGroups.end(), group);
      size_t index = it - bankGroups.begin();
      if (it == bankGroups.end()) {
        bankGroups.push_back(group);
        bankSlots.emplace_back();
      }
      bankSlots[index].push_back(int(i));
    }
  }
  void chooseMappedSlot(int slot) {
    std::lock_guard<std::mutex> lock(m->guard);
    if (mappedBank == m->catalog && observed == m->generation.load()) {
      m->selectedUserSound = -1;
      m->requestedSlot = slot;
      m->quietSlices = 0;
    }
  }
  bool triedFolder = false;
  enum { SoundControls, PlayControls, UserSoundControls, RoutingControls, SystemControls };
  int controlGroup = SoundControls;
  static constexpr int InternalInfoRow = SystemControls + 1;
  const char *groups[5] = {"Sound", "Play", "Save / Load", "Routing", "System"};
  const std::vector<int> groupKeys[5] = {
      {6, 4, 5, 2}, {11, 12, 13, 10, 3, 0, 1}, {}, {}, {8, 7, 9}};
  bool systemPresetHelp(uint32_t fingerprint) const {
    return controlGroup == SystemControls && native && native->fingerprint == fingerprint;
  }
  int routingBank = 0;
  static constexpr float routingCellWidth = 21.f;
  static constexpr float firstRouteY = 35.f;
  static constexpr float firstPitchY = 34.f;
  static constexpr float firstOutputY = 74.f;
  static constexpr float assignmentRowH = 7.5f;
  static constexpr float visibleRouteRowH = 10.f;
  struct OutputRow { int jack; bool mono; };
  struct OutputRows {
    std::array<OutputRow, FM1::OUTPUTS> rows;
    int count = 0;
  };
  OutputRows outputRows() const {
    OutputRows result;
    const auto modes = slotHost->monoOutputPairs.load();
    for (int jack = 0; jack < FM1::OUTPUTS; jack += 2) {
      const bool mono = modes & (1u << (jack / 2));
      result.rows[result.count++] = {jack, mono};
      if (mono) result.rows[result.count++] = {jack + 1, true};
    }
    return result;
  }
  float outputRowHeight(int count) const {
    return std::min(assignmentRowH, (box.size.y - firstOutputY - 2.f) / count);
  }
  int outputValue(OutputRow row, int slot) const {
    const auto* engine = slot ? slotHost->secondSlot.load() : slotHost;
    if (!engine) return 0;
    return row.mono ? engine->outputRoute(row.jack, 1u << (row.jack / 2))
                    : engine->routes[row.jack / 2].load();
  }
  float routingDivider() const { return box.size.x * .62f; }
  float routingCells() const { return box.size.x - 2 * routingCellWidth - 3.f; }
  float routingTargetX() const { return routingDivider() * .36f; }
  float routingAmountX() const { return routingDivider() * .73f; }
  float routingPager() const { return routingDivider() - 49.f; }
  std::vector<std::string> engines;
  static constexpr float clearSearchWidth = 14.f;
  std::string engineQuery;
  bool focusSearch = false;
  bool searchingEngines() const {
    return m && m->picking && !(slotHost && slotHost->slotChooser);
  }
  void onSelectText(const SelectTextEvent& e) override {
    if (!searchingEngines() || e.codepoint < 32 || e.codepoint == 127) return;
    engineQuery += string::UTF32toUTF8({char32_t(e.codepoint)});
    locateEngine();
    e.consume(this);
  }
  void onSelectKey(const SelectKeyEvent& e) override {
    if (!searchingEngines() || e.action == GLFW_RELEASE) return;
    if (e.key == GLFW_KEY_BACKSPACE) {
      if (!engineQuery.empty()) engineQuery.resize(string::UTF8PrevCodepoint(engineQuery, engineQuery.size()));
      if (engineQuery.empty()) refresh(); else locateEngine();
    } else if (e.key == GLFW_KEY_ESCAPE) {
      if (engineQuery.empty()) toggle();
      else { engineQuery.clear(); refresh(); }
    } else if (e.key == GLFW_KEY_ENTER || e.key == GLFW_KEY_KP_ENTER) {
      if (e.action == GLFW_PRESS) activate();
    } else if (e.key == GLFW_KEY_UP || e.key == GLFW_KEY_DOWN) {
      if (!engines.empty()) {
        cursor = clamp(cursor + (e.key == GLFW_KEY_DOWN ? 1 : -1), 0, int(engines.size()) - 1);
        offset = clamp(offset, std::max(0, cursor - rows() + 1), cursor);
      }
    } else if (e.key < GLFW_KEY_SPACE || e.key > GLFW_KEY_GRAVE_ACCENT ||
               (e.mods & (GLFW_MOD_CONTROL | GLFW_MOD_SUPER | GLFW_MOD_ALT))) return;
    e.consume(this);
  }
  static constexpr int rowH = 11;
  int rows() const { return std::max(1, (int(box.size.y) - 25) / rowH); }
  float width() const { return box.size.x - box.size.y; }
  float split() const {
    const bool aprilBrowser = presetsOpen && native &&
      native->fingerprint == experimental_browser::April;
    return width() * (aprilBrowser ? .47f : .35f);
  }
  void locateEngine() {
    const auto query = string::lowercase(engineQuery);
    int partial = -1;
    for (size_t i = 0; i < engines.size(); ++i) {
      const auto pos = string::lowercase(engines[i]).find(query);
      if (pos == 0) { partial = int(i); break; }
      if (pos != std::string::npos && partial < 0) partial = int(i);
    }
    cursor = partial;
    if (cursor >= 0)
      offset = clamp(cursor - rows() / 2, 0, std::max(0, int(engines.size()) - rows()));
  }
  void refresh() {
    engines.clear();
    std::lock_guard<std::mutex> lock(m->guard);
    for (const auto &item : m->bank) {
      if (item.second.contentHash == shrubFingerprint || string::lowercase(item.first) == "shrub")
        continue;
      engines.push_back(item.first);
    }
    std::stable_sort(engines.begin(), engines.end(), [](const std::string &a, const std::string &b) {
      return string::lowercase(a) < string::lowercase(b);
    });
    if (!engineQuery.empty()) { locateEngine(); return; }
    auto current = std::find(engines.begin(), engines.end(), m->bankKey);
    if (current == engines.end())
      current = std::find(engines.begin(), engines.end(), m->name);
    if (current == engines.end() && string::lowercase(system::getExtension(m->name)) == ".fwsc")
      current = std::find(engines.begin(), engines.end(), system::getStem(m->name));
    cursor = current == engines.end() ? 0 : int(current - engines.begin());
    offset = clamp(cursor - rows() + 1, 0,
                   std::max(0, (int)engines.size() - rows()));
  }
  bool presetsOpen = false, infoOpen = false;
  float infoOffset = 0, infoLimit = 0;
  const EngineInfo *infoEntry = nullptr;
  void openInfo() {
    infoOffset = infoLimit = 0;
    infoEntry = nullptr;
    infoOpen = true;
  }
  void toggle() {
    if (slotHost && slotHost->slotChooser) return;
    presetsOpen = infoOpen = false;
    m->picking = !m->picking;
    engineQuery.clear();
    focusSearch = m->picking;
    m->browseDelta = 0;
    m->confirm = false;
    if (!m->picking)
      return;
    if (m->restoreFactoryBrowser.exchange(false) || !triedFolder) {
      triedFolder = true;
      std::string dir;
      {
        std::lock_guard<std::mutex> lock(m->guard);
        if (m->bank.empty())
          dir = m->directory;
      }
      if (!dir.empty())
        m->importBank(dir);
      if (pluginInstance)
        m->importBank(asset::plugin(pluginInstance, "Firmwares"));
    }
    refresh();
  }
  void activate() {
    if (cursor >= 0 && cursor < (int)engines.size() && m->switchEngine(engines[cursor]))
      m->picking = false;
  }
  void step() override {
    widget::OpaqueWidget::step();
    armMix();
    if (slotHost && slotHost->focusedEngine() != m) {
      m->picking = false;
      m = slotHost->focusedEngine();
      observed = m->generation.load() ^ 1u;
      triedFolder = false;
      draggingFeluccaFx = feluccaEntryArmed = false;
      dragFeluccaFx = paintedFeluccaFx = 0;
      paintedBaudFx = 0;
      paintedAprilHome = -1;
      slotHint.clear();
      presetOffset = groupOffset = 0;
      update = {};
    }
    if (!m)
      return;
    if (slotHost) {
      slotHost->serviceUserLibraryWrite();
      if (auto* other = slotHost->secondSlot.load())
        other->serviceUserLibraryWrite();
    }
    unsigned generation = m->generation.load();
    if (observed != generation) {
      presetsOpen = infoOpen = false;
      if (controlGroup != RoutingControls) controlGroup = SoundControls;
      observed = generation;
      setCatalog();
      observedSlot = lastRequested = -1;
      category = 0;
      presetOffset = 0;
    }
    const int shortcutPage = m->shortcutPage.exchange(0);
    if (!m->picking && shortcutPage == engine_shortcuts::Browser && (mappedBank || native || m->shrub)) {
      infoOpen = false;
      presetsOpen = !presetsOpen;
    }
    if (!m->picking && shortcutPage == engine_shortcuts::Info) {
      if (infoOpen) infoOpen = false;
      else openInfo();
    }
    if (!infoOpen && presetsOpen) followNativeSlot();
    if (native && presetsOpen) {
      std::lock_guard<std::mutex> lock(m->guard);
      if (native == m->nativeCatalog) {
        // Read back changes made from the native panel on these engines.
        const bool readActivePreset = !m->rfmWobble &&
            (native->fingerprint == 3895436371u || native->fingerprint == 1313098800u ||
             native->fingerprint == 3364944073u);
        lastRequested = readActivePreset ? fm_native_factory_slot(m->core) : m->selectedNative;
        if (lastRequested < 0 && !readActivePreset && !m->dreams && native->fingerprint != 1335198298u)
          lastRequested = native_browser::slot(*native, m->lcd.data());
        nativeBusy = m->sceneStage != 0 || m->requestedSlot >= 0 || m->bubbaRecall >= 0 || m->experimentalSelection.type ||
                     (m->dreamAwait >= 0 && !m->dreamConfirm);
        lastExperimentalAction = m->selectedExperimentalAction;
        experimentalHint = m->dreamConfirm ? "Confirm on SEL" : m->experimentalMessage;
        if (experimentalHint.empty() && m->bubbaLoaded && m->bubbaChannel >= 0)
          experimentalHint = "Track MIDI ch " + std::to_string(m->bubbaChannel.load() + 1);
        if (experimentalHint.empty() && native->fingerprint == experimental_browser::Sloop &&
            lastExperimentalAction == experimental_browser::Kit && m->followSloopBrowser) {
          const int ch = m->pitchGateChannel();
          experimentalHint = ch < 0 ? "Drum MIDI Off" : "Drums: CV/Gate ch " + std::to_string(ch + 1);
        }
      }
    }
    if (mappedBank) {
      std::lock_guard<std::mutex> lock(m->guard);
      if (mappedBank == m->catalog)
        lastRequested = fm_catalog::readSlot(*mappedBank, m->lcd.data());
    }
    if (!m->picking)
      return;
    if (focusSearch && searchingEngines()) {
      APP->event->setSelectedWidget(this);
      focusSearch = false;
    }
    int delta = m->browseDelta.exchange(0);
    if (delta && !engines.empty()) {
      cursor = clamp(cursor + delta, 0, (int)engines.size() - 1);
      offset = clamp(offset, std::max(0, cursor - rows() + 1), cursor);
    }
    if (m->confirm.exchange(false))
      activate();
  }
  void onHoverScroll(const HoverScrollEvent &e) override {
    if (infoOpen) {
      infoOffset = clamp(infoOffset - e.scrollDelta.y, 0.f, infoLimit);
      e.consume(this);
      return;
    }
    if (m && e.pos.x < width() && (m->picking || presetsOpen)) {
      int delta = e.scrollDelta.y > 0 ? -1 : e.scrollDelta.y < 0 ? 1 : 0;
      if (m->picking)
        offset =
            clamp(offset + delta, 0, std::max(0, (int)engines.size() - rows()));
      else if (native) {
        if (e.pos.x < split()) groupOffset = clamp(groupOffset+delta,0,std::max(0,int(native->groups.size())-rows()));
        else presetOffset = clamp(presetOffset+delta,0,std::max(0,int(native->groups[category].items.size())-rows()));
      } else if (mappedBank) {
        if (e.pos.x < split())
          groupOffset = clamp(groupOffset + delta, 0, std::max(0, int(bankGroups.size()) - rows()));
        else
          presetOffset = clamp(presetOffset + delta, 0, std::max(0, int(bankSlots[category].size()) - rows()));
      } else
        presetOffset = clamp(presetOffset + delta, 0,
                             std::max(0, boundaries[category + 1] -
                                             boundaries[category] - rows()));
      e.consume(this);
    }
  }
  bool effectsInNativeHeader() const {
    return native && native->fingerprint == 2339798705u;
  }
  float effectsStart() const {
    return effectsInNativeHeader() ? width() + box.size.y * .39f : width() - 45.f;
  }
  float effectsWidth() const { return effectsInNativeHeader() ? 42.f : 45.f; }
  float editorHeaderEnd() const { return effectsInNativeHeader() ? width() : effectsStart(); }
  bool requestEffects(Vec pos) {
    if (pos.y < 0.f || pos.y >= (effectsInNativeHeader() ? 9.f : 12.f) ||
        pos.x < effectsStart() || pos.x >= effectsStart() + effectsWidth()) return false;
    std::lock_guard<std::mutex> lock(m->guard);
    if (!m->core || m->effectAccess.mode == native_effects::Unavailable) return false;
    m->invalidateMotionTarget();
    m->effectsRequested = true;
    return true;
  }
  void clickList(Vec pos) {
    if (infoOpen) {
      if (pos.y < 19 && pos.x > box.size.x - 50) infoOpen = false;
      else if (pos.y >= box.size.y - 16) {
        if (pos.x < 30) infoOffset = std::max(0.f, infoOffset - 55);
        else if (pos.x < 75) infoOffset = std::min(infoLimit, infoOffset + 55);
        else if (infoEntry && pos.x >= box.size.x * .68f)
          system::openBrowser(infoEntry->developer);
        else if (infoEntry && pos.x >= box.size.x * .32f)
          system::openBrowser(infoEntry->url);
      }
      return;
    }
    if (!m->picking && pos.y < 12) {
      if (presetsOpen && pos.x >= editorHeaderEnd() - 42.f) {
        presetsOpen = !presetsOpen;
        return;
      }
    }
    if (pos.y < (m->picking ? 25 : 15)) {
      if (m->picking && pos.y < 13) {
        if (!engineQuery.empty() && pos.x >= width() - clearSearchWidth) {
          engineQuery.clear();
          refresh();
        }
        APP->event->setSelectedWidget(this);
        return;
      }
      if (m->picking && pos.x > width() * .62f) {
        m->chooseBank();
        refresh();
      } else
        toggle();
      return;
    }
    if (pos.y < 25) {
      if (presetsOpen && native && !m->picking) {
        if (pos.x < split() && int(native->groups.size()) > rows()) {
          int end=int(native->groups.size())-1;
          groupOffset=(groupOffset+rows()>end)?0:groupOffset+rows();
        } else if (pos.x >= width()-30) {
          int next = presetOffset/rows()+(pos.x < width()-15 ? -1 : 1);
          int end=(int(native->groups[category].items.size())-1)/rows();
          presetOffset=clamp(next,0,end)*rows();
        }
      } else if (presetsOpen && mappedBank && !m->picking && pos.x >= width() - 30) {
        int lastPage = (int(bankSlots[category].size()) - 1) / rows();
        int page = presetOffset / rows() + (pos.x < width() - 15 ? -1 : 1);
        presetOffset = clamp(page, 0, lastPage) * rows();
      } else if (presetsOpen && m->shrub && !m->picking && pos.x >= width() - 30) {
        int lastPage = (boundaries[category + 1] - boundaries[category] - 1) / rows();
        int page = presetOffset / rows() + (pos.x < width() - 15 ? -1 : 1);
        presetOffset = clamp(page, 0, lastPage) * rows();
      }
      return;
    }
    int row = int(pos.y - 25) / rowH;
    if (row >= rows())
      return;
    if (m->picking) {
      if (row + offset < (int)engines.size()) {
        cursor = row + offset;
        activate();
      }
    } else if (presetsOpen && native) {
      if (pos.x < split()) {
        int g=groupOffset+row;
        if (g<int(native->groups.size())) { category=g; presetOffset=0; slotHint.clear(); }
      } else {
        const auto &items=native->groups[category].items;
        if (row+presetOffset<int(items.size())) chooseNative(items[row+presetOffset]);
      }
    } else if (presetsOpen && mappedBank) {
      if (pos.x < split()) {
        if (row + groupOffset < int(bankGroups.size())) {
          category = row + groupOffset;
          presetOffset = 0;
        }
      } else if (row + presetOffset < int(bankSlots[category].size())) {
        chooseMappedSlot(bankSlots[category][row + presetOffset]);
      }
    } else if (presetsOpen && m->shrub) {
      if (pos.x < split()) {
        if (row < 8) {
          category = row;
          presetOffset = 0;
        }
      } else {
        int slot = boundaries[category] + presetOffset + row;
        if (slot < boundaries[category + 1]) {
          m->program = slot;
          lastRequested = slot;
        }
      }
    } else if (pos.x < split()) {
      const bool hasPresets = mappedBank || native || m->shrub;
      if (hasPresets && row == 1) {
        presetsOpen = true;
      } else {
        const int group = hasPresets && row > 1 ? row - 1 : row;
        if (group <= SystemControls) controlGroup = group;
        else if (group == InternalInfoRow && pos.x < split() * .45f) openInfo();
      }
    } else if (controlGroup == UserSoundControls) {
      clickUserSound(row);
    } else if (systemPresetHelp(366094792u) && row >= 3 && row <= 4) {
      {
        std::lock_guard<std::mutex> lock(m->guard);
        m->selectedUserSound = -1;
      }
      m->panelKeys.fetch_or(1u << (row == 3 ? 1 : 0));
    } else if (controlGroup == PlayControls && row == (int)groupKeys[1].size()) {
      m->noteHold = !m->noteHold.load();
    } else if (row < (int)groupKeys[controlGroup].size()) {
      if (controlGroup == SystemControls && groupKeys[controlGroup][row] == 9) {
        std::lock_guard<std::mutex> lock(m->guard);
        m->selectedUserSound = -1;
      }
      m->panelKeys.fetch_or(1u << groupKeys[controlGroup][row]);
    }
  }
  struct LiveSoundMenu : ui::Menu {
    std::function<void()> refresh;
    steady_clock::time_point nextRefresh{};
    void step() override {
      const auto now = steady_clock::now();
      if (now >= nextRefresh) {
        refresh();
        nextRefresh = now + milliseconds(100);
      }
      ui::Menu::step();
    }
  };

  struct PresetRecallItem : ui::MenuItem {
    std::function<void()> recall;
    void onAction(const ActionEvent&) override { recall(); }
    void onButton(const ButtonEvent& e) override {
      if (e.button == GLFW_MOUSE_BUTTON_RIGHT) {
        e.consume(this);
        return;
      }
      ui::MenuItem::onButton(e);
    }
  };

  using SoundLibrary = std::map<std::string,std::vector<uint8_t>>;
  static SoundLibrary readSoundLibrary(const std::string& directory, uint32_t fingerprint) {
    SoundLibrary library;
    for (const auto& path : system::getEntries(directory)) {
      if (system::getExtension(path) != ".efmsound") continue;
      auto data = FM1::readLibrarySound(path,fingerprint);
      const auto name = FM1::recordName(data);
      if (!name.empty() && system::getFilename(FM1::librarySoundPath(directory,name)) ==
                           system::getFilename(path))
        library.emplace(name,std::move(data));
    }
    return library;
  }

  void clickUserSound(int row) {
    if (row != 0 && row != 1) return;
    auto* engine = m;
    unsigned generation;
    uint32_t fingerprint;
    std::string directory, associated;
    {
      std::lock_guard<std::mutex> lock(engine->guard);
      if (!engine->hasUserSoundBank() || !engine->core) return;
      generation = engine->generation.load();
      fingerprint = engine->nativeCatalog->fingerprint;
      directory = engine->userSoundFolder();
      if (engine->selectedUserSound >= 0) associated = engine->userPresetName;
    }
    using Job = FM1::UserSoundJob;
    const auto* host = slotHost;
    const auto hostId = host->id;
    const auto present = [host,hostId] { return APP->engine->getModule(hostId) == host; };
    const auto submit = [engine,generation,directory,present](Job job, int slot, const std::string& name,
                             bool persistent, bool replace, const std::vector<uint8_t>& record) {
      if (!present()) return;
      const bool exists = persistent && system::exists(FM1::librarySoundPath(directory,name));
      std::lock_guard<std::mutex> lock(engine->guard);
      if (engine->generation != generation) return;
      if (replace && (!exists || engine->selectedUserSound < 0 || engine->userPresetName != name)) {
        engine->userSoundStatus = "Preset changed";
        return;
      }
      if (persistent && !replace && exists) {
        engine->userSoundStatus = "Name already exists";
        return;
      }
      if (!engine->requestUserSound(job,slot,name)) {
        if (engine->migratingUserPreset) engine->userSoundStatus = "Importing presets…";
        else if (engine->userSoundJob == Job::Idle)
          engine->userSoundStatus = "Name: 1–12 ASCII characters";
        return;
      }
      engine->userLibrarySave = persistent;
      engine->userLibraryReplace = replace;
      engine->userLibraryRecord = record;
    };
    if (row == 1) {
      auto* menu = createMenu<LiveSoundMenu>();
      menu->refresh = [menu,engine,generation,directory,fingerprint,submit,present,
                       previousLibrary=SoundLibrary{},previousPending=false,initialized=false]() mutable {
        if (!present()) {
          menu->parent->requestDelete();
          return;
        }
        bool pending;
        {
          std::lock_guard<std::mutex> lock(engine->guard);
          if (engine->generation != generation) {
            menu->parent->requestDelete();
            return;
          }
          pending = engine->legacyUserPresetCursor >= 0;
        }
        auto library = readSoundLibrary(directory,fingerprint);
        if (initialized && library == previousLibrary && pending == previousPending) return;
        initialized = true;
        previousLibrary = std::move(library);
        previousPending = pending;
        menu->clearChildren();
        for (const auto& entry : previousLibrary) {
          auto* item = createMenuItem<PresetRecallItem>(entry.first);
          item->recall = [submit,name=entry.first,record=entry.second] {
            submit(Job::Import,-1,name,false,false,record);
          };
          menu->addChild(item);
        }
        if (pending)
          menu->addChild(createMenuLabel("Importing older presets…"));
        else if (previousLibrary.empty())
          menu->addChild(createMenuLabel("No saved presets"));
      };
      menu->refresh();
      menu->nextRefresh = steady_clock::now() + milliseconds(100);
      return;
    }
    const auto saveForm = [submit](ui::Menu* menu) {
      auto* field = new ui::TextField;
      field->placeholder = "New preset name";
      field->box.size.x = 170;
      menu->addChild(field);
      menu->addChild(createMenuItem("Save New Sound","",[submit,field] {
        submit(Job::SaveNew,-1,field->text,true,false,{});
      }));
    };
    auto* menu = createMenu();
    const auto associatedRecord = associated.empty() ? std::vector<uint8_t>{} :
        FM1::readLibrarySound(FM1::librarySoundPath(directory,associated),fingerprint);
    if (associatedRecord.empty()) {
      saveForm(menu);
      return;
    }
    menu->addChild(createMenuLabel(associated));
    menu->addChild(createMenuItem("Save","",[submit,associated] {
      auto* confirm = createMenu();
      confirm->addChild(createMenuLabel("Replace " + associated + "?"));
      confirm->addChild(createMenuItem("Replace","",[submit,associated] {
        submit(Job::SaveNew,-1,associated,true,true,{});
      }));
    }));
    menu->addChild(createMenuItem("Save As","",[saveForm] { saveForm(createMenu()); }));
  }

  template<class Label>
  void drawUserSound(Label label, float bankWidth) {
    std::lock_guard<std::mutex> lock(m->guard);
    const auto row = [&](int n, const std::string& text, bool enabled = false) {
      label(split(), 25 + n * rowH, width() - split(), text, enabled, bankWidth);
    };
    if (!m->hasUserSoundBank()) {
      row(0,"Bank access unavailable");
      row(1,"Use native System Save");
      row(2,"where supported");
      return;
    }
    row(0,"Save",true);
    row(1,"Load",true);
    const auto& status = m->userSoundStatus;
    row(2,status == "Loaded" ? "" : status == "Saved to sound library" ? "Saved to library" :
          status == "Writing sound library…" ? "Writing library…" :
          status == "Saved locally; library write failed" ? "Library write failed" : status);

  }

  void drawPanel(NVGcontext *vg, const std::string &name,
                 const std::string &status) {
    float w = width();
    auto label = [&](float x, float y, float maxWidth, const std::string &s,
                     bool selected = false, float fillWidth = 0.f, float height = rowH) {
      nvgSave(vg);
      nvgScissor(vg, x, y, maxWidth, height);
      if (selected) {
        nvgBeginPath(vg);
        nvgRect(vg, x, y, fillWidth > 0.f ? std::min(fillWidth,maxWidth) : maxWidth, height);
        nvgFillColor(vg, nvgRGB(30, 109, 117));
        nvgFill(vg);
      }
      nvgFillColor(vg, nvgRGB(190, 235, 234));
      nvgText(vg, x + 2, y + std::min(9.f,height-1.f), s.c_str(), nullptr);
      nvgRestore(vg);
    };
    nvgFontSize(vg, 9);
    const auto paddedWidth = [vg](const char* text) {
      return nvgTextBounds(vg,0,0,text,nullptr,nullptr) + 5.f;
    };
    if (m && m->picking) {
      const float searchX = paddedWidth("Pick Engine");
      label(0, 1, searchX, "Pick Engine");
      nvgBeginPath(vg);
      nvgRoundedRect(vg, searchX, 1, w-searchX-1, 11, 2);
      nvgFillColor(vg, nvgRGB(38, 66, 72));
      nvgFill(vg);
      const float fieldEnd = engineQuery.empty() ? w : w - clearSearchWidth;
      label(searchX+1, 1, fieldEnd-searchX-2, engineQuery.empty() ? "Search..." : engineQuery);
      if (!engineQuery.empty()) {
        const float cx = w - clearSearchWidth / 2;
        nvgBeginPath(vg);
        nvgMoveTo(vg, cx-2.5f, 4); nvgLineTo(vg, cx+2.5f, 9);
        nvgMoveTo(vg, cx+2.5f, 4); nvgLineTo(vg, cx-2.5f, 9);
        nvgStrokeColor(vg, nvgRGB(200, 235, 234));
        nvgStrokeWidth(vg, 1.3f);
        nvgStroke(vg);
      }
      label(w * .62f, 13, w * .38f, "+ Folder");
      std::string notice;
      {
        std::lock_guard<std::mutex> lock(m->guard);
        notice = m->bankMessage;
      }
      label(0, 13, w * .62f, cursor < 0 ? "No match" : std::to_string(engines.size()) + " engines");
      if (engines.empty() && !notice.empty()) label(0, 25, w, notice);
      std::lock_guard<std::mutex> lock(m->guard);
      for (int i = 0; i < rows() && i + offset < (int)engines.size(); ++i) {
        const auto &key = engines[i + offset];
        const auto entry = m->bank.find(key);
        if (entry == m->bank.end())
          continue;
        const bool active = m->firmwareLoaded && m->package == entry->second.bytes;
        const bool host = active ? bool(m->rfmWobble) : m->hostBuildFor(key, entry->second) != nullptr;
        const bool selected = i + offset == cursor;
        const int y = 25 + i * rowH;
        const float markerWidth = host ? 0.f : paddedWidth("e");
        label(0, y, w - markerWidth, key, selected);
        if (!host)
          label(w - markerWidth, y, markerWidth, "e", selected);
      }
      return;
    }
    std::string display = name;
    if (string::lowercase(system::getExtension(name)) == ".fwsc")
      display = system::getStem(name);
    if (infoOpen) {
      const auto *entry = findEngineInfo(display.c_str(), native ? native->fingerprint : 0);
      nvgBeginPath(vg);
      nvgRoundedRect(vg, 1, 1, box.size.x - 2, box.size.y - 2, 4);
      nvgFillColor(vg, nvgRGB(11, 29, 35));
      nvgFill(vg);
      label(5, 4, box.size.x - 56, display);
      label(box.size.x - 44, 4, 40, "Close");
      nvgFillColor(vg, nvgRGB(204, 231, 229));
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
      infoEntry = entry;
      std::string text = entry ? std::string(entry->summary) +
          "\n\nFIRST SOUND\n" + entry->tip +
          "\n\nCONTROLS & SOUND DESIGN\n" + entry->controls +
          "\n\nPATCH IDEA\n" + entry->idea +
          "\n\nDEVELOPER\n" + entry->credit + "\nFirmware " +
          entry->version + "\n" + entry->license :
          "No engine notes for this imported firmware.";
      const float top = 19, bottom = box.size.y - 17;
      float bounds[4];
      nvgTextBoxBounds(vg, 7, top, box.size.x - 16, text.c_str(), nullptr, bounds);
      infoLimit = std::max(0.f, bounds[3] - bottom + 3);
      infoOffset = clamp(infoOffset, 0.f, infoLimit);
      nvgSave(vg);
      nvgIntersectScissor(vg, 5, top, box.size.x - 10, bottom - top);
      nvgTextBox(vg, 7, top - infoOffset, box.size.x - 16, text.c_str(), nullptr);
      nvgRestore(vg);
      nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
      if (infoLimit > 0) {
        label(4, bottom + 2, 24, "Up");
        label(31, bottom + 2, 40, "Down");
      }
      if (entry) {
        label(box.size.x * .32f, bottom + 2, box.size.x * .35f, "Project / docs");
        label(box.size.x * .68f, bottom + 2, box.size.x * .32f, "Developer");
      }
      return;
    }
    label(0, 1, editorHeaderEnd() - (presetsOpen ? 42.f : 0.f), "Engine > " + display);
    if (presetsOpen) label(editorHeaderEnd() - 42.f, 1, 42.f, "Controls");
    if (m) {
      std::lock_guard<std::mutex> lock(m->guard);
      if (m->effectAccess.mode != native_effects::Unavailable) {
        const char *text = m->effectsHeld ? "FX Held" : m->effectAccess.mode == native_effects::Sends ? "FX Sends" : "Effects";
        label(effectsStart(),effectsInNativeHeader() ? 0.f : 1.f,effectsWidth(),text,true,
              paddedWidth(text),effectsInNativeHeader() ? 9.f : rowH);
      }
    }
    if (presetsOpen && native) {
      const auto &items = native->groups[category].items;
      int pages=(int(items.size())+rows()-1)/rows();
      label(0,13,split(),int(native->groups.size())>rows()?"Group >":"Group");
      std::string heading = nativeBusy ? "Loading" : native->groups[category].name;
      if (pages>1) {
        heading = nativeBusy ? heading : (std::to_string(1+presetOffset/rows())+"/"+std::to_string(pages));
        label(w-30,13,15,"<"); label(w-15,13,15,">");
      }
      const bool engineHint = (native->fingerprint == 2962478199u ||
                               native->fingerprint == 158820944u) && !nativeBusy;
      const auto &hint = slotHint.empty() && (experimentalGroup == category || engineHint)
        ? experimentalHint : slotHint;
      label(split(),13,w-split()-(pages>1?30:0),hint.empty() ? heading : hint);
      for (int i=0;i<rows();++i) {
        float y=25+i*rowH;
        if (i+groupOffset<int(native->groups.size()))
          label(0,y,split()-(native->fingerprint == experimental_browser::April ? 3.f : 0.f),
                native->groups[i+groupOffset].name,i+groupOffset==category);
        if (i+presetOffset>=int(items.size())) continue;
        const auto &item=items[i+presetOffset];
        label(split(), y, w - split(), nativeLabel(item),
              (item.action == 3 || (lastExperimentalAction && item.action == lastExperimentalAction)) &&
              item.id == lastRequested);
      }
    } else if (presetsOpen && mappedBank) {
      label(0, 13, split(), mappedBank->protector ? "Style" : "Category");
      label(split(), 13, w - split() - 30, mappedBank->protector ? "Songs" : "Patches");
      const auto &slots = bankSlots[category];
      if (int(slots.size()) > rows()) {
        label(w - 30, 13, 15, "<");
        label(w - 15, 13, 15, ">");
      }
      for (int i = 0; i < rows(); ++i) {
        if (i + groupOffset < int(bankGroups.size()))
          label(0, 25 + i * rowH, split(), bankGroups[i + groupOffset], i + groupOffset == category);
        if (i + presetOffset < int(slots.size())) {
          int slot = slots[i + presetOffset];
          label(split(), 25 + i * rowH, w - split(), std::to_string(slot + 1) + " " + mappedBank->entries[slot].name, slot == lastRequested);
        }
      }
    } else if (presetsOpen && m && m->shrub) {
      label(0, 13, split(), "Category");
      label(split(), 13, w - split() - 30, "Patches");
      if (boundaries[category + 1] - boundaries[category] > rows()) {
        label(w - 30, 13, 15, "<");
        label(w - 15, 13, 15, ">");
      }
      for (int i = 0; i < 8; ++i)
        label(0, 25 + i * rowH, split(), categories[i], i == category);
      for (int i = 0; i < rows(); ++i) {
        int n = boundaries[category] + presetOffset + i;
        if (n >= boundaries[category + 1])
          break;
        static const LocalPresetLabels emptyNames;
        static const auto localNames = readLocalPresetLabels(asset::user("EFM Rack/local-preset-labels.json"));
        const auto text = numberedPresetLabel(n, m->localPresetCatalog ? localNames : emptyNames);
        label(split(), 25 + i * rowH, w - split(), text, n == lastRequested);
      }
    } else {
      if (!m || (status != "Running" && controlGroup != RoutingControls)) {
        label(0, 21, w, status);
        label(0, 36, w, "A: Pick Engine");
        label(0, 47, split(), "Routing");
        return;
      }
      label(0, 13, split(), "Controls");
      label(split(), 13, w - split(),
            controlGroup == UserSoundControls ? "User Presets" : controlGroup == RoutingControls ? "" : "FM-1 buttons");
      bool hasPresets = mappedBank || native || m->shrub;
      for (int i = 0; i <= SystemControls; ++i) {
        int row = hasPresets && i > 0 ? i + 1 : i;
        label(0, 25 + row * rowH, split(), groups[i], i == controlGroup);
      }
      if (hasPresets) label(0, 25 + rowH, split(), "Presets");
      label(0,25 + (InternalInfoRow + hasPresets) * rowH,split(),"Info");
      if (controlGroup == UserSoundControls) {
        drawUserSound(label,paddedWidth("User Presets"));
      } else {
        for (int i = 0; i < (int)groupKeys[controlGroup].size(); ++i)
          label(split(), 25 + i * rowH, w - split(), FM1::nativeAction(groupKeys[controlGroup][i]));
        if (systemPresetHelp(2339798705u)) {
          label(split(), 25 + 3 * rowH, w - split(), "Tap Save to reach USER");
          label(split(), 25 + 4 * rowH, w - split(), "User slot: knob 1");
          label(split(), 25 + 5 * rowH, w - split(), "Save: knob 4 CW twice");
          label(split(), 25 + 6 * rowH, w - split(), "Load: knob 2 CW twice");
        } else if (systemPresetHelp(366094792u)) {
          label(split(), 25 + 3 * rowH, w - split(), "OCT+ / Confirm");
          label(split(), 25 + 4 * rowH, w - split(), "OCT- / Back");
          label(split(), 25 + 5 * rowH, w - split(), "User slot: knob 1");
          label(split(), 25 + 6 * rowH, w - split(), "Select action, then OCT+");
        }
        if (controlGroup == PlayControls)
          label(split(), 25 + groupKeys[1].size() * rowH, w - split(),
                m->noteHold ? "Note Hold: On" : "Note Hold: Off", m->noteHold);
      }
    }
  }
  // The caller holds the module guard and supplies the frame being painted.
  std::pair<std::string, std::string> idleChoralPreset() const {
    if (!m->nativeCatalog || m->nativeCatalog->fingerprint != experimental_browser::Choral ||
        m->selectedExperimentalAction != experimental_browser::Sound ||
        std::any_of(m->lcd.begin(), m->lcd.end(), [](uint16_t pixel) { return pixel != 0; }))
      return {};
    for (const auto &group : m->nativeCatalog->groups) {
      for (const auto &item : group.items) {
        if (item.id == m->selectedNative) {
          const auto slot = std::to_string(item.id & 127);
          return {std::string(group.name) + "  " + (slot.size() == 1 ? "0" : "") + slot,
                  item.name};
        }
      }
    }
    return {};
  }
  std::pair<std::string, std::string> paintedChoralPreset;
  const char *paintedFeluccaNotice = "";
  void copyLcdPixels(const FM1& engine) {
    for (size_t i = 0; i < engine.lcd.size(); ++i) {
      const uint16_t pixel = engine.lcd[i];
      pixels[4 * i] = ((pixel >> 11) & 31) * 255 / 31;
      pixels[4 * i + 1] = ((pixel >> 5) & 63) * 255 / 63;
      pixels[4 * i + 2] = (pixel & 31) * 255 / 31;
    }
  }
  void drawLcd(NVGcontext *vg, float left, float side) {
    if (m && steady_clock::now() >= update) {
      {
        std::lock_guard<std::mutex> lock(m->guard);
        paintedBaudFx = m->baudFxView;
        paintedAprilHome = m->aprilHomeView;
        paintedFeluccaFx = m->feluccaFxView;
        paintedFeluccaLayout = paintedFeluccaFx ? fm_felucca_fx_layout(m->core) : 0;
        paintedFeluccaNotice = m->feluccaNotice;
        paintedGeneration = m->generation;
        paintedChoralPreset = idleChoralPreset();
        copyLcdPixels(*m);
      }
      if (image < 0) {
        context = vg;
        image =
            nvgCreateImageRGBA(vg, 240, 240, NVG_IMAGE_NEAREST, pixels.data());
      } else
        nvgUpdateImage(vg, image, pixels.data());
      update = steady_clock::now() + milliseconds(40);
    }
    if (image >= 0) {
      nvgBeginPath(vg);
      nvgRect(vg, left, 0, side, side);
      nvgFillPaint(vg, nvgImagePattern(vg, left, 0, side, side, 0, image, 1));
      nvgFill(vg);
    }
  }
  // Reference coordinates are also used for hit testing at every Rack zoom.
  Vec overviewPoint(float x, float y) const {
    return {x * box.size.x / 1278.f, y * box.size.y / 535.f};
  }
  Vec overviewCoordinates(Vec pos) const {
    return {pos.x * 1278.f / box.size.x, pos.y * 535.f / box.size.y};
  }
  math::Rect overviewScreen(int slot) const {
    return slot ? math::Rect({804, 43}, {465, 453})
                : math::Rect({14, 44}, {455, 453});
  }
  static std::string overviewCaption(std::string name) {
    if (string::lowercase(system::getExtension(name)) == ".fwsc")
      name = system::getStem(name);
    static const std::regex version(R"([ -][vV]?[0-9]+(?:\.[0-9]+)+(?:[- ].*)?$)");
    return std::regex_replace(name, version, "");
  }
  void drawOverview(NVGcontext *vg) {
    if (!slotHost) return;
    nvgSave(vg);
    nvgScale(vg, box.size.x / 1278.f, box.size.y / 535.f);
    const auto rounded = [&](float x, float y, float w, float h, float radius, NVGcolor fill) {
      nvgBeginPath(vg);
      nvgRoundedRect(vg,x,y,w,h,radius);
      nvgFillColor(vg,fill);
      nvgFill(vg);
    };
    const bool refresh = steady_clock::now() >= overviewUpdate;
    if (!overviewCaptionFont)
      overviewCaptionFont = APP->window->loadFont(asset::system("res/fonts/Nunito-Bold.ttf"));
    for (int slot = 0; slot < 2; ++slot) {
      const NVGcolor accent = slot ? nvgRGB(255, 194, 115) : nvgRGB(12, 234, 249);
      FM1* engine = slot ? slotHost->secondSlot.load() : slotHost;
      const auto rect = overviewScreen(slot);
      int& preview = overviewImages[slot];
      if (refresh && engine && engine->firmwareLoaded) {
        std::unique_lock<std::mutex> lock(engine->guard,std::try_to_lock);
        if (lock.owns_lock()) {
          overviewNames[slot] = overviewCaption(engine->name);
          copyLcdPixels(*engine);
          context = vg;
          if (preview < 0)
            preview = nvgCreateImageRGBA(vg,240,240,NVG_IMAGE_NEAREST,pixels.data());
          else nvgUpdateImage(vg,preview,pixels.data());
        }
      } else if (!engine || !engine->firmwareLoaded) {
        overviewNames[slot]="Empty slot - click to load";
        if (preview>=0) {
          nvgDeleteImage(vg,preview);
          preview=-1;
        }
      }
      if (preview >= 0) {
        const float size = std::min(rect.size.x,rect.size.y);
        const auto center = rect.getCenter();
        nvgBeginPath(vg);
        nvgRect(vg,center.x-size/2,center.y-size/2,size,size);
        nvgFillPaint(vg,nvgImagePattern(vg,center.x-size/2,center.y-size/2,size,size,0,preview,1));
        nvgFill(vg);
      }
      nvgSave(vg);
      nvgFontFaceId(vg, overviewCaptionFont ? overviewCaptionFont->handle : APP->window->uiFont->handle);
      constexpr float captionSize = 39.f;
      nvgFontSize(vg, captionSize);
      nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGB(228, 232, 234));
      const auto& name = overviewNames[slot];
      const float width = nvgTextBounds(vg, 0, 0, name.c_str(), nullptr, nullptr);
      const float limit = std::min(rect.size.x, rect.size.y) - 10.f;
      if (width > limit) nvgFontSize(vg, captionSize * limit / width);
      nvgText(vg, rect.getCenter().x, rect.pos.y - 27.f, name.c_str(), nullptr);
      nvgRestore(vg);
      const auto value = [&](FM1::MixControl control) {
        return slotHost->params[FM1::mixParam(slot, control)].getValue();
      };
      const float voltage = engine ? engine->meterVoltage.load(std::memory_order_relaxed) : 0.f;
      const float meterX = slot ? 673.f : 611.f;
      for (int led = 0; led < 10; ++led) {
        const float threshold = 5.f * std::pow(10.f,(led-9)*.15f);
        if (voltage >= threshold) {
          const float y=302.f-led*22.f;
          rounded(meterX-11,y-8,22,16,5,slot?nvgRGB(255,170,3):accent);
        }
      }
      const float faderX = slot ? 745.f : 533.f;
      const float faderY = 310.f - 196.f * value(FM1::LEVEL) / 1.5f;
      rounded(faderX-27,faderY-14,54,28,6,mixColor(FM1::mixParam(slot,FM1::LEVEL),accent));
      if (value(FM1::MUTE) >= .5f)
        rounded(slot?668.f:515.f,342.f,94.f,46.f,10,nvgRGBA(255,63,44,95));
      const float panX = slot ? 723.f : 554.f;
      const float angle = value(FM1::PAN) * 2.3f;
      nvgBeginPath(vg);
      nvgMoveTo(vg,panX+11*std::sin(angle),437-11*std::cos(angle));
      nvgLineTo(vg,panX+31*std::sin(angle),437-31*std::cos(angle));
      nvgStrokeColor(vg,mixColor(FM1::mixParam(slot,FM1::PAN),accent));
      nvgStrokeWidth(vg,7.f);
      nvgStroke(vg);
    }
    const float x=638.f+94.f*slotHost->params[FM1::CROSSFADE].getValue();
    rounded(x-13,491,26,31,5,mixColor(FM1::CROSSFADE,nvgRGB(236,241,242)));
    if (overviewDrag >= 0 && (!mixMoved || mixStarted != steady_clock::time_point{})) {
      const bool recording = mixStarted != steady_clock::time_point{};
      const bool slotB = overviewDrag == FM1::mixParam(1,FM1::LEVEL) ||
                         overviewDrag == FM1::mixParam(1,FM1::PAN);
      const char *name = overviewDrag == FM1::CROSSFADE ? "A/B" :
          (overviewDrag-FM1::SLOT_MIX)%3 == FM1::PAN ? (slotB ? "PAN B" : "PAN A") :
          (slotB ? "LEVEL B" : "LEVEL A");
      const auto rect = overviewScreen(slotB);
      const float y = rect.pos.y + rect.size.y - 78.f;
      rounded(rect.pos.x,y,rect.size.x,78.f,8.f, recording ? nvgRGB(155,24,30) : nvgRGB(31,43,45));
      nvgFontFaceId(vg, overviewCaptionFont ? overviewCaptionFont->handle : APP->window->uiFont->handle);
      nvgFillColor(vg,nvgRGB(255,255,255));
      nvgFontSize(vg,45.f);
      nvgTextAlign(vg,NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
      const std::string label = std::string(recording ? "REC  " : "Hold to record  ") + name;
      nvgText(vg,rect.getCenter().x,y+39.f,label.c_str(),nullptr);
    }
    nvgRestore(vg);
    if (refresh) overviewUpdate = steady_clock::now() + milliseconds(40);
  }
  static constexpr float audioInputRowY = 116.f;
  float audioInputCells() const { return routingDivider()-76.f; }
  int routingRouteAt(Vec pos) const {
    if (pos.x < 0 || pos.x >= routingDivider() || pos.y < firstRouteY ||
        pos.y >= firstRouteY + 8 * visibleRouteRowH)
      return -1;
    return routingBank * 8 + int((pos.y - firstRouteY) / visibleRouteRowH);
  }
  void clickRouting(Vec pos, bool menuClick = false) {
    if (menuClick && (pos.y < firstOutputY || pos.x < routingCells())) return;
    if (pos.y < 15.f) {
      if (pos.x >= box.size.x - 54.f) controlGroup = SoundControls;
      else if (pos.x >= routingPager() && pos.x < routingDivider() - 3.f)
        routingBank = pos.x >= routingPager() + 23.f;
      return;
    }
    if (pos.y >= 15.f && pos.y < 25.f) {
      const int jack = int(pos.x * modulation::sourceCount / box.size.x);
      if (jack >= 0 && jack < modulation::sourceCount) slotHost->toggleInputMode(jack);
      return;
    }
    if (!menuClick && pos.y>=audioInputRowY && pos.y<box.size.y &&
        pos.x>=audioInputCells() && pos.x<audioInputCells()+72.f) {
      const float x=pos.x-audioInputCells();
      const int slot=x>=36.f;
      if (x-36.f*slot<11.f) slotHost->toggleStereoInput(slot);
      else createMenu()->addChild(new StereoInputTrimSlider(slotHost,slot));
      return;
    }
    const int route = routingRouteAt(pos);
    if (route >= 0) {
      const auto current = slotHost->modulationRoute(route);
      if (pos.x >= routingAmountX() - 2.f) {
        if (isModulationNote(current)) {
          appendModulationNoteControls(createMenu(), slotHost, route);
        } else {
          routingAmountDrag = route;
          routingDragDepth = current.depth;
          routingAmountMotion = 0.f;
          routingAmountScrubbed = false;
        }
      } else if (pos.x >= routingTargetX() - 2.f) {
        auto* menu = createMenu();
        menu->addChild(createMenuLabel("Edit route"));
        appendModulationRouteMenu(menu, slotHost, route);
      } else {
        appendModulationSources(createMenu(), slotHost, route);
      }
      return;
    }
    if (pos.x < routingCells() || pos.x >= routingCells() + 2 * routingCellWidth)
      return;
    const int slot = pos.x >= routingCells() + routingCellWidth;
    if (pos.y >= firstPitchY && pos.y < firstPitchY + 4 * assignmentRowH) {
      slotHost->toggleMatrixCell(int((pos.y - firstPitchY) / assignmentRowH), slot);
      return;
    }
    const auto output = outputRows();
    const float height = outputRowHeight(output.count);
    if (pos.y < firstOutputY || pos.y >= firstOutputY + height * output.count) return;
    const auto row = output.rows[int((pos.y - firstOutputY) / height)];
    if (menuClick) {
      auto* menu = createMenu();
      const auto label = row.mono ? "Output " + std::to_string(row.jack + 1) :
          "Pair " + std::to_string(row.jack / 2 + 1);
      menu->addChild(createMenuLabel(label + (slot ? " · Slot B" : " · Slot A")));
      auto* host = slotHost;
      for (int route = row.mono ? -1 : 0; route <= 2; ++route) {
        const char* names[] = {"Follow pair routing", "Off", "Engine", "Audio input"};
        menu->addChild(createMenuItem(names[route + 1], "", [host, row, slot, route] {
          auto* engine = slot ? host->ensureSecondSlot() : host;
          if (row.mono) engine->monoRoutes[row.jack] = route;
          else engine->routes[row.jack / 2] = route;
        }));
      }
      return;
    }
    const int next = outputValue(row, slot) ? 0 : 1;
    auto* engine = slot ? slotHost->ensureSecondSlot() : slotHost;
    if (row.mono) engine->monoRoutes[row.jack] = next;
    else engine->routes[row.jack / 2] = next;
  }

  static std::string routeAmountLabel(const modulation::Route& route) {
    if (isModulationNote(route))
      return "Note " + std::to_string(route.note);
    return modulationDepthValue(route.depth) + "%";
  }

  void drawRouting(NVGcontext* vg) {
    nvgFontFaceId(vg, APP->window->uiFont->handle);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    const auto text = [&](float x, float y, const std::string& value) {
      nvgFillColor(vg, nvgRGB(205, 228, 230));
      nvgText(vg, x, y, value.c_str(), nullptr);
    };
    const auto cell = [&](float x, float y, float w, float h, bool on) {
      nvgBeginPath(vg);
      nvgRoundedRect(vg, x, y, w, h, 1.5f);
      nvgFillColor(vg, on ? nvgRGB(27, 101, 107) : nvgRGB(16, 42, 51));
      nvgFill(vg);
    };
    const float leftEnd = routingDivider();
    const float assignments = leftEnd + 4.f;
    nvgFontSize(vg, 9.f);
    text(4, 8, "Routing");
    cell(box.size.x - 54, 1, 51, 13, false);
    text(box.size.x - 50, 8, "Engine");
    nvgFontSize(vg, 7.5f);
    for (int p = 0; p < 2; ++p) {
      const float x = routingPager() + p * 23;
      cell(x, 1, 22, 13, routingBank == p);
      text(x + 2, 8, p ? "9–16" : "1–8");
    }
    for (int jack = 0; jack < modulation::sourceCount; ++jack) {
      const float w = box.size.x / modulation::sourceCount;
      cell(jack * w + 1.f, 15.f, w - 2.f, 10.f, slotHost->inputIsGate(jack));
      text(jack * w + 3.f, 20.f, slotHost->inputModeLabel(jack));
    }
    nvgBeginPath(vg);
    nvgRect(vg, leftEnd, 26.f, 1.f, box.size.y - 28.f);
    nvgFillColor(vg, nvgRGB(31, 65, 72));
    nvgFill(vg);
    const float sourceX = 19.f, targetX = routingTargetX(), amountX = routingAmountX();
    text(sourceX, 30, "Source");
    text(targetX, 30, "Route");
    text(amountX, 30, "Amount");
    nvgFontSize(vg, 9.f);
    for (int i = 0; i < 8; ++i) {
      const int row = routingBank * 8 + i;
      const auto route = slotHost->modulationRoute(row);
      const float y = firstRouteY + i * visibleRouteRowH;
      cell(2, y, leftEnd - 5, visibleRouteRowH - 1, route.target != modulation::Off);
      text(4, y + 5, std::to_string(row + 1));
      text(sourceX, y + 5, slotHost->inputModeLabel(route.source));
      text(targetX, y + 5, modulation::targets[route.target]);
      const float amountEnd = leftEnd - 4.f;
      cell(amountX - 2.f, y + .5f, amountEnd - amountX + 2.f, visibleRouteRowH - 2.f, false);
      text(amountX, y + 5, routeAmountLabel(route));
      nvgBeginPath(vg);
      if (isModulationNote(route)) {
        nvgMoveTo(vg, amountEnd - 7.f, y + 4.f);
        nvgLineTo(vg, amountEnd - 5.f, y + 6.f);
        nvgLineTo(vg, amountEnd - 3.f, y + 4.f);
      } else {
        for (float x = amountEnd - 8.f; x <= amountEnd - 4.f; x += 2.f) {
          nvgMoveTo(vg, x, y + 3.f);
          nvgLineTo(vg, x, y + 7.f);
        }
      }
      nvgStrokeWidth(vg, .8f);
      nvgStrokeColor(vg, nvgRGB(121, 167, 173));
      nvgStroke(vg);
    }
    nvgFontSize(vg,7.f);
    text(41.f,audioInputRowY+3.5f,"Stereo Audio In");
    for (int slot=0;slot<2;++slot) {
      const float x=audioInputCells()+36.f*slot;
      auto* engine=slot ? slotHost->secondSlot.load() : slotHost;
      const bool supported=engine && engine->nativeAudioInput.load();
      cell(x,audioInputRowY,10.f,7.f,slotHost->stereoInputEnabled(slot) && supported);
      text(x+2.f,audioInputRowY+3.5f,slot?"B":"A");
      cell(x+11.f,audioInputRowY,24.f,7.f,false);
      text(x+13.f,audioInputRowY+3.5f,
          std::to_string(int(std::round(slotHost->stereoInputTrim[slot].load()*100)))+"%");
    }
    const auto drawAssignments = [&](float top, int first, const char* title) {
      nvgFontSize(vg, 8.5f);
      text(assignments, top - 5.f, title);
      for (int slot = 0; slot < 2; ++slot)
        text(routingCells() + slot * routingCellWidth + 7.f, top - 5.f, slot ? "B" : "A");
      nvgFontSize(vg, 7.5f);
      for (int i = 0; i < 4; ++i) {
        const float y = top + i * assignmentRowH;
        text(assignments, y + assignmentRowH / 2, std::string(first ? "Pair " : "Lane ") + std::to_string(i + 1));
        for (int slot = 0; slot < 2; ++slot) {
          const float x = routingCells() + slot * routingCellWidth;
          const int value = slotHost->matrixValue(first + i, slot);
          cell(x, y, routingCellWidth - 1.f, assignmentRowH - 1.f, value != 0);
          text(x + 4, y + assignmentRowH / 2, value == 2 ? "In" : value ? "On" : "Off");
        }
      }
    };
    drawAssignments(firstPitchY, 0, "Pitch/Gate");
    const auto output = outputRows();
    const float height = outputRowHeight(output.count);
    nvgFontSize(vg, 8.f);
    text(assignments, firstOutputY - 5.f, "Outputs");
    text(routingCells() + 7.f, firstOutputY - 5.f, "A");
    text(routingCells() + routingCellWidth + 7.f, firstOutputY - 5.f, "B");
    nvgFontSize(vg, std::min(8.f, height + .2f));
    for (int i = 0; i < output.count; ++i) {
      const auto row = output.rows[i];
      const float y = firstOutputY + i * height;
      text(assignments, y + height / 2,
           std::string(row.mono ? "Output " : "Pair ") +
           std::to_string(row.mono ? row.jack + 1 : row.jack / 2 + 1));
      for (int slot = 0; slot < 2; ++slot) {
        const float x = routingCells() + slot * routingCellWidth;
        const int value = outputValue(row, slot);
        cell(x, y, routingCellWidth - 1.f, height - 1.f, value != 0);
        text(x + 4, y + height / 2, value == 2 ? "In" : value ? "On" : "Off");
      }
    }
  }
  void draw(const DrawArgs &d) override {
    auto *vg = d.vg;
    if (!m && pluginInstance) {
      if (!browserDisplay) browserDisplay = APP->window->loadImage(asset::plugin(pluginInstance, "res/browser-display.png"));
      if (browserDisplay) {
        nvgBeginPath(vg);
        nvgRect(vg, 0, 0, box.size.x, box.size.y);
        nvgFillPaint(vg, nvgImagePattern(vg, 0, 0, box.size.x, box.size.y, 0, browserDisplay->handle, 1));
        nvgFill(vg);
        return;
      }
    }
    if (slotHost && slotHost->slotChooser) {
      drawOverview(vg);
      return;
    }
    nvgBeginPath(vg);
    nvgRoundedRect(vg, 0, 0, box.size.x, box.size.y, 2);
    nvgFillColor(vg, nvgRGB(4, 14, 20));
    nvgFill(vg);
    if (slotHost && !infoOpen && !presetsOpen && !m->picking && controlGroup == RoutingControls) {
      drawRouting(vg);
      return;
    }
    std::string name = "EFM Rack", status = "SD: load firmware";
    if (m) {
      std::lock_guard<std::mutex> lock(m->guard);
      name = m->name;
      status = m->status;
    }
    float side = box.size.y;
    drawLcd(vg, box.size.x - side, side);
    nvgFontFaceId(vg, APP->window->uiFont->handle);
    if (!infoOpen && !paintedChoralPreset.second.empty()) {
      const float x = box.size.x - side * .5f;
      nvgSave(vg);
      nvgScissor(vg, box.size.x - side, 0, side, side);
      nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
      nvgFillColor(vg, nvgRGB(130, 174, 178));
      nvgFontSize(vg, 10);
      nvgText(vg, x, side * .42f, paintedChoralPreset.first.c_str(), nullptr);
      nvgFillColor(vg, nvgRGB(218, 246, 245));
      nvgFontSize(vg, 14);
      float textWidth = nvgTextBounds(vg, 0, 0, paintedChoralPreset.second.c_str(), nullptr, nullptr);
      if (textWidth > side - 12) nvgFontSize(vg, 14 * (side - 12) / textWidth);
      nvgText(vg, x, side * .57f, paintedChoralPreset.second.c_str(), nullptr);
      nvgRestore(vg);
    }
    if (!infoOpen && paintedFeluccaFx) {
      nvgSave(vg);
      nvgFontSize(vg, 8.f);
      nvgFillColor(vg, *paintedFeluccaNotice ? nvgRGB(245, 211, 145) : nvgRGB(182, 211, 213));
      nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
      const char *hint = *paintedFeluccaNotice ? paintedFeluccaNotice : paintedFeluccaLayout == 4 ? "Drag the active faders" : paintedFeluccaLayout == 5 ? "Drag left or right" : paintedFeluccaLayout >= 6 ? "Drag a fader" : "Drag · Click % to type";
      nvgText(vg, box.size.x - side / 2, side * .82f, hint, nullptr);
      nvgRestore(vg);
    }
    drawPanel(vg, name, status);
  }
};
void Screen::onButton(const ButtonEvent &e) {
  if (!m || e.action != GLFW_PRESS)
    return;
  if (e.button == GLFW_MOUSE_BUTTON_RIGHT && slotHost && !slotHost->slotChooser &&
      !infoOpen && !presetsOpen && !m->picking && controlGroup == UserSoundControls &&
      e.pos.x >= split() && e.pos.x < width() && e.pos.y >= 25 && e.pos.y < 25 + 2 * rowH) {
    e.consume(this);
    return;
  }
  if (e.button == GLFW_MOUSE_BUTTON_RIGHT && slotHost && !slotHost->slotChooser &&
      !infoOpen && !presetsOpen && !m->picking && controlGroup == RoutingControls) {
    clickRouting(e.pos, true);
    e.consume(this);
    return;
  }
  if (e.button != GLFW_MOUSE_BUTTON_LEFT && !(e.button==GLFW_MOUSE_BUTTON_RIGHT && slotHost && slotHost->slotChooser)) return;
  if (slotHost && slotHost->slotChooser) {
    const Vec at = overviewCoordinates(e.pos);
    overviewDrag = -1;
    for (int slot = 0; slot < 2; ++slot) {
      if (!overviewScreen(slot).contains(at)) continue;
      auto* engine = slot ? slotHost->secondSlot.load() : slotHost;
      if (e.button == GLFW_MOUSE_BUTTON_RIGHT) {
        createMenu()->addChild(createMenuItem(slot ? "Unload engine B" : "Unload engine A", "", [host=slotHost, slot, engine] {
          if (!engine || !engine->firmwareLoaded) return;
          auto* action = new UnloadEngineAction(*host, slot, *engine);
          if (!action->state || !engine->clearEngine(true)) { delete action; return; }
          APP->history->push(action);
        }, !engine || !engine->firmwareLoaded));
        e.consume(this);
        return;
      }
      if (e.button == GLFW_MOUSE_BUTTON_LEFT) {
        slotHost->enterSlot(slot);
        if (!slotHost->focusedEngine()->firmwareLoaded) {
          step();
          if (!m->picking) toggle();
        }
        e.consume(this);
        return;
      }
    }
    if (at.x >= 520.f && at.x <= 750.f && at.y >= 489.f && at.y <= 529.f) {
      overviewDrag = FM1::CROSSFADE;
    } else {
      for (int slot = 0; slot < 2; ++slot) {
        const float fader = slot ? 745.f : 533.f;
        const float muteX = slot ? 715.f : 562.f;
        const float panX = slot ? 723.f : 554.f;
        if (std::abs(at.x - fader) <= 31.f && at.y >= 90.f && at.y < 329.f)
          overviewDrag = FM1::mixParam(slot, FM1::LEVEL);
        else if (e.button == GLFW_MOUSE_BUTTON_LEFT && std::abs(at.x - muteX) <= 48.f && at.y >= 340.f && at.y < 391.f) {
          auto* mute = slotHost->getParamQuantity(FM1::mixParam(slot, FM1::MUTE));
          mute->setValue(mute->getValue() < .5f ? 1.f : 0.f);
        } else if (std::hypot(at.x - panX,at.y - 437.f) <= 39.f)
          overviewDrag = FM1::mixParam(slot, FM1::PAN);
      }
    }
    if (overviewDrag >= 0) {
      if (e.button == GLFW_MOUSE_BUTTON_RIGHT) {
        const int id=std::exchange(overviewDrag,-1);
        auto *menu=createMenu();
        menu->addChild(createMenuItem("Clear recording","",[host=slotHost,id]{host->clearMix(id);}));
      } else {
        mixPressTravel = 0.f;
        mixPressed=steady_clock::now();
        mixStarted={};
        mixMoved=mixOverrun=false;
        mixTake={};
        mixWasPlaying=slotHost->pauseMix(overviewDrag);
      }
    }
    e.consume(this);
    return;
  }
  if (slotHost && !infoOpen && !presetsOpen && !m->picking && controlGroup == RoutingControls) {
    routingAmountDrag = -1;
    clickRouting(e.pos);
    e.consume(this);
    return;
  }
  feluccaEntryArmed = false;
  if (!infoOpen && !m->picking && requestEffects(e.pos)) {
    e.consume(this);
    return;
  }
  if (infoOpen || e.pos.x < width()) {
    lastFeluccaClickTrack = 0;
    clickList(e.pos);
    e.consume(this);
  } else if (clickAprilHomeTab(e.pos) || clickFeluccaValue(e.pos) || armFeluccaSlider(e.pos) || clickBaudFx(e.pos))
    e.consume(this);
}
struct SlotBar : widget::OpaqueWidget {
  FM1 *host = nullptr;
  void step() override {
    visible = host && !host->slotChooser;
    Widget::step();
  }
  void draw(const DrawArgs &args) override {
    if (!host || host->slotChooser) return;
    auto *vg = args.vg;
    nvgBeginPath(vg);
    nvgRoundedRect(vg,0,0,box.size.x,box.size.y,2);
    nvgFillColor(vg,nvgRGB(23,38,41));
    nvgFill(vg);
    nvgFontFaceId(vg,APP->window->uiFont->handle);
    nvgFontSize(vg,8);
    nvgTextAlign(vg,NVG_ALIGN_CENTER|NVG_ALIGN_MIDDLE);
    nvgFillColor(vg,nvgRGB(238,244,245));
    nvgText(vg,box.size.x/2,box.size.y/2,"Close",nullptr);
  }
  void onButton(const ButtonEvent &e) override {
    if (!host || host->slotChooser || e.button != GLFW_MOUSE_BUTTON_LEFT || e.action != GLFW_PRESS) return;
    host->openSlotChooser();
    e.consume(this);
  }
};
struct InputModeLabel : widget::OpaqueWidget {
  FM1* host = nullptr;
  int jack = 0;
  void draw(const DrawArgs&) override {}
  void onButton(const ButtonEvent& event) override {
    if (host && event.button == GLFW_MOUSE_BUTTON_LEFT && event.action == GLFW_PRESS) {
      host->toggleInputMode(jack);
      event.consume(this);
    }
  }
};

static void appendClipperProfileMenu(ui::Menu* menu, FM1* engine) {
  menu->addChild(createSubmenuItem("FM-1 Clipper encoders", "", [engine](ui::Menu* options) {
    static constexpr const char* labels[] = {
      "Firmware CC (pass through)", "EDIT · MACROS (16–19)", "HYBRID Home (74, 71, 16, 17)",
      "SAMPLE Home (knobs 2–4: 74, 73, 72)",
      "ANALOG Home (74, 71, 73, 72)", "WAVE Home (knobs 2–3: 74, 71)"
    };
    for (int profile=FM1::FirmwareCC; profile<=FM1::ClipperWaveHome; ++profile)
      options->addChild(createCheckMenuItem(labels[profile], "",
        [engine, profile] { return engine->clipperProfile.load()==profile; },
        [engine, profile] { engine->clipperProfile=profile; }));
  }));
}

struct FM1Widget : ModuleWidget {
  Screen* screen = nullptr;
  static Vec point(float x, float y) { return {420 * x / 1826, 380 * y / 1646}; }
  FM1Widget(FM1 *m) {
    setModule(m);
    box.size = {420, 380};
    auto *face = new Face;
    face->box.size = box.size;
    setPanel(face);
    box.size = {420, 380};
    auto *s = screen = new Screen;
    s->m = m;
    s->slotHost = m;
    s->box.pos = point(145,145);
    s->box.size = point(1278,535);
    addChild(s);
    auto *slots = new SlotBar;
    slots->host = m;
    slots->box.size = {28, 10};
    slots->box.pos = {s->box.pos.x + 5.f,s->box.pos.y + s->box.size.y - 13.f};
    addChild(slots);
    const int xs[] = {235, 581, 933, 1282, 1628};
    const int ys[] = {183, 306, 413, 522, 628};
    for (int i = 0; i < 5; i++) {
      auto *dial = createParamCentered<Dial>(point(xs[i], 871), m, i);
      dial->owner = m;
      dial->index = i;
      addParam(dial);
      if (i == 1 && m) {
        auto *zone = new Zone;
        zone->box.pos = point(1554, ys[i] - 42);
        zone->box.size = point(192, 84);
        zone->action = [s] { s->toggle(); };
        zone->name = "Button A";
        addChild(zone);
      } else {
        addParam(createParamCentered<Push>(point(1651, ys[i]), m, FM1::BUTTON + i));
      }
    }
    const int ix[] = {108, 267, 428, 587};
    const int ox[] = {1259, 1414, 1568, 1722};
    for (int i = 0; i < 4; ++i) {
      for (int row = 0; row < 2; ++row) {
        const int input = i + 4 * row;
        const int output = 2 * i + row;
        const int y = row ? 1425 : 1210;
        const Vec inCenter = point(ix[i], y);
        const Vec outCenter = point(ox[i], y);
        auto* source = new InputModeLabel;
        source->host = m;
        source->jack = input;
        source->box.size = {31, 10};
        source->box.pos = {inCenter.x - 15.5f, inCenter.y - 23.f};
        addChild(source);
        addInput(createInputCentered<NamedPort>(inCenter, m, input));
        addOutput(createOutputCentered<OutputJack>(outCenter, m, output));
      }
    }
    addInput(createInputCentered<InvisiblePort>(point(817, 1149), m, FM1::CLOCK));
    addInput(createInputCentered<InvisiblePort>(point(1003, 1149), m, FM1::RESET));
    addInput(createInputCentered<NamedPort>(point(909, 1427), m, FM1::AUDIO));
    if (m) {
      auto zone = [&](int x, int y, int w, std::function<void()> action, const char* label = "") {
        auto* target = new Zone;
        target->box.pos = point(x - w / 2, y - 43);
        target->box.size = point(w, 86);
        target->action = std::move(action);
        target->name = label;
        addChild(target);
      };
      auto midiInput = [m] {
        auto* engine = m->focusedEngine();
        auto* menu = createMenu();
        app::appendMidiMenu(menu, &engine->midiInput);
        appendClipperProfileMenu(menu, engine);
      };
      zone(817, 1334, 105, midiInput, "MIDI In");
      zone(1003, 1334, 105, [m] { app::appendMidiMenu(createMenu(), &m->focusedEngine()->midiOutput); }, "MIDI Out");
      zone(772, 1520, 132, midiInput);
      zone(1053, 1520, 152, [m] { m->focusedEngine()->openFile(); });
    }
  }
  void appendContextMenu(ui::Menu *menu) override {
    auto *host = dynamic_cast<FM1 *>(module);
    if (!host)
      return;
    auto *m = host->focusedEngine();
    menu->addChild(createMenuItem("Choose engine slot…", "", [host] { host->openSlotChooser(); }));
    menu->addChild(createMenuItem("Load Wobble Host Audition", "", [host] {
      const auto file = asset::plugin(pluginInstance, "Firmwares/Clipper 1.3.1.fwsc");
      host->focusedEngine()->load(FM1::rfmWobbleName, FM1::readBytes(file));
    }));
    menu->addChild(createMenuItem("Load After Images STRINGS Host Audition", "", [host] {
      const auto file = asset::plugin(pluginInstance, "Firmwares/after-images-3.1.fwsc");
      host->focusedEngine()->load(FM1::rfmAfterName, FM1::readBytes(file));
    }));
    menu->addChild(createMenuItem("Separate stereo outs: A → 1/2, B → 3/4", "",
      [host] { host->splitEngineOutputs(); }));
    menu->addChild(createMenuItem("Routing matrix", "", [this, host] {
      host->slotChooser = false;
      screen->presetsOpen = screen->infoOpen = host->focusedEngine()->picking = false;
      screen->controlGroup = Screen::RoutingControls;
    }));
    menu->addChild(createSubmenuItem("Host runtime auditions", "", [host](ui::Menu* sub) {
      for (const auto& candidate : FM1::hostCandidates) {
        sub->addChild(createMenuItem(candidate.label, "", [host, candidate] {
          const auto file=asset::plugin(pluginInstance,"Firmwares/"+std::string(candidate.hardware));
          host->focusedEngine()->load(candidate.label,FM1::readBytes(file));
        }));
      }
    }));
    if (m->name == "after-images-3.1")
      menu->addChild(createMenuItem("Audition this After Images patch on Host", "", [m] {
        std::vector<uint8_t> package, flash;
        {
          std::lock_guard<std::mutex> lock(m->guard);
          package=m->package;
          const uint8_t* data=nullptr;
          if (!m->core) return;
          const auto size=fm_snapshot(m->core,&data);
          if (size) flash.assign(data,data+size);
        }
        if (flash.empty()) {
          WARN("After Images host audition: no saved state available");
          return;
        }
        m->load(FM1::rfmAfterSavedName,std::move(package),flash,false);
      }));
    menu->addChild(createSubmenuItem("Modulation matrix", "", [host](ui::Menu* sub) {
      appendModulationMenu(sub, host);
    }));
    menu->addChild(createSubmenuItem("Slot routing", "", [host](ui::Menu *sub) {
      auto* b = host->secondSlot.load();
      sub->addChild(createCheckMenuItem("Mix unplugged B into A with default routing", "",
        [host] { return host->foldUnpatchedB.load(); },
        [host] { host->foldUnpatchedB = !host->foldUnpatchedB.load(); }));
      if (b && b->firmwareLoaded && !host->defaultOutputRouting(b))
        sub->addChild(createMenuLabel("Custom outputs · pair 2 fold is off"));
      for (int lane = 0; lane < 4; ++lane)
        sub->addChild(createSubmenuItem("Pitch/Gate " + std::to_string(lane + 1), "",
          [host, lane](ui::Menu *choices) {
            const char *names[] = {"Off", "Slot A", "Slot B", "Both slots"};
            for (int route = 0; route < 4; ++route)
              choices->addChild(createCheckMenuItem(names[route], "",
                [host, lane, route] {
                  return (host->matrixValue(lane, 0) | (host->matrixValue(lane, 1) << 1)) == route;
                },
                [host, lane, route] { host->setPitchRoute(lane, route); }));
          }));
      for (int pair = 0; pair < 4; ++pair)
        sub->addChild(createSubmenuItem("Output pair " + std::to_string(pair + 1), "",
          [host, pair](ui::Menu *choices) {
            const char *names[] = {"Off", "Slot A", "Slot B", "Both slots", "Audio input monitor"};
            for (int route = 0; route < 5; ++route)
              choices->addChild(createCheckMenuItem(names[route], "",
                [host, pair, route] {
                  auto *other = host->secondSlot.load();
                  int a = host->routes[pair], b = other ? int(other->routes[pair]) : 0;
                  return (a == 2 || b == 2 ? 4 : (a == 1 ? 1 : 0) | (b == 1 ? 2 : 0)) == route;
                },
                [host, pair, route] {
                  if (route & 2) host->ensureSecondSlot();
                  host->routes[pair] = route == 4 ? 2 : route & 1;
                  if (auto *other = host->secondSlot.load())
                    other->routes[pair] = (route & 2) != 0;
                }));
          }));
    }));
    menu->addChild(createSubmenuItem("Play", "", [m](ui::Menu *sub) {
      sub->addChild(createCheckMenuItem("Note Hold", "",
          [m] { return m->noteHold.load(); }, [m] { m->noteHold = !m->noteHold.load(); }));
    }));
    menu->addChild(createMenuItem("Save Setup…", "", [m] { m->chooseSetup(true); }));
    menu->addChild(createMenuItem("Load Setup…", "", [m] { m->chooseSetup(false); }));
    menu->addChild(
        createMenuItem("Load FM-1 firmware…", "", [m] { m->openFile(); }));
    {
      std::lock_guard<std::mutex> lock(m->guard);
      if (m->acceptsBaudBank())
        menu->addChild(createMenuItem("Import Baud Girl preset bank…", "", [m] { m->chooseBaudBank(); }));
    }
    menu->addChild(createSubmenuItem(
        "Emulated clock (reloads firmware)", "", [m](ui::Menu *sub) {
          for (int mhz : {80, 120, 160, 240, 320})
            sub->addChild(createCheckMenuItem(
                std::to_string(mhz) + " MHz", "",
                [m, mhz] { return m->clockMHz == mhz; },
                [m, mhz] {
                  auto *state = m->dataToJson();
                  json_object_set_new(state, "mhz", json_integer(mhz));
                  m->dataFromJson(state);
                  json_decref(state);
                }));
        }));
    menu->addChild(createSubmenuItem("Firmware folder", "", [m](ui::Menu *sub) {
      for (auto &file : system::getEntries(
               m->directory.empty() ? asset::user("") : m->directory)) {
        if (string::lowercase(system::getExtension(file)) == ".fwsc")
          sub->addChild(createMenuItem(system::getFilename(file), "",
                                       [m, file] { m->readPath(file); }));
      }
      sub->addChild(createMenuItem("Browse…", "", [m] { m->openFile(); }));
    }));
    menu->addChild(createSubmenuItem("MIDI input", "", [m](ui::Menu *sub) {
      app::appendMidiMenu(sub, &m->midiInput);
      appendClipperProfileMenu(sub, m);
    }));
    menu->addChild(
        createSubmenuItem("Firmware USB MIDI output", "", [m](ui::Menu *sub) {
          app::appendMidiMenu(sub, &m->midiOutput);
        }));
    for (int i = 0; i < 4; i++)
      menu->addChild(createSubmenuItem(
          "CV " + std::to_string(i + 1) + " assignment", "",
          [m, i](ui::Menu *sub) {
            for (int j = 0; j < 5; j++)
              sub->addChild(createCheckMenuItem(
                  j ? "Native knob " + std::to_string(j) : "Pitch (1 V/oct)",
                  "", [m, i, j] { return m->cvRoute[i] == j; },
                  [m, i, j] { m->cvRoute[i] = j; }));
          }));
    menu->addChild(
        createSubmenuItem("Pitch/gate MIDI channel", "", [m](ui::Menu *sub) {
          if (m->sloopLoaded)
            sub->addChild(createCheckMenuItem(
                "Follow sloopDX browser", "", [m] { return m->followSloopBrowser.load(); },
                [m] { m->followSloopBrowser = true; }));
          if (m->bubbaLoaded)
            sub->addChild(createCheckMenuItem(
                "Follow Bubba track", "", [m] { return m->followBubbaTrack.load(); },
                [m] { m->followBubbaTrack = true; }));
          for (int i = 0; i < 16; i++)
            sub->addChild(createCheckMenuItem(
                std::to_string(i + 1), "", [m, i] {
                  return m->channel == i && (!m->sloopLoaded || !m->followSloopBrowser) &&
                         (!m->bubbaLoaded || !m->followBubbaTrack);
                },
                [m, i] {
                  m->channel = i;
                  m->followSloopBrowser = false;
                  if (m->bubbaLoaded) m->followBubbaTrack = false;
                }));
        }));
    for (int p = 0; p < 4; p++)
      menu->addChild(createSubmenuItem(
          "Output pair " + std::to_string(p + 1), "", [m, p](ui::Menu *sub) {
            const char *choices[] = {"Off", "Engine stereo",
                                     "Audio input monitor"};
            for (int i = 0; i < 3; i++)
              sub->addChild(createCheckMenuItem(
                  choices[i], "", [m, p, i] { return m->routes[p] == i; },
                  [m, p, i] { m->routes[p] = i; }));
          }));
    for (int p = 2; p < 5; p++)
      menu->addChild(createSubmenuItem(
          std::string("Button ") + char('A' + p - 1), "",
          [m, p](ui::Menu *sub) {
            sub->addChild(createCheckMenuItem("Engine default", "",
                [m, p] { return m->keys[p] < 0; },
                [m, p] { m->keys[p] = -1; }));
            for (int i = 0; i < 14; i++)
              sub->addChild(createCheckMenuItem(
                  FM1::nativeAction(i), "", [m, p, i] { return m->keys[p] == i; },
                  [m, p, i] { m->keys[p] = i; }));
          }));
  }
};
Model *modelFM1 = createModel<FM1, FM1Widget>("FM1Rack");
void init(Plugin *p) {
  pluginInstance = p;
  p->addModel(modelFM1);
}
