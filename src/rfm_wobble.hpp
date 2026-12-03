#pragma once
#include <wasmtime.h>
#include <wasi.h>
#include <array>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <iterator>
#include <vector>


struct RfmPlayer {
  wasm_engine_t *engine = nullptr;
  wasmtime_store_t *store = nullptr;
  wasmtime_linker_t *linker = nullptr;
  wasmtime_module_t *module = nullptr;
  wasmtime_instance_t instance{};
  wasmtime_memory_t memory{};
  wasmtime_context_t *context = nullptr;
  wasmtime_func_t tick{}, frame{}, idle{}, audio{}, midi{};
  std::array<int,34> layout{};
  std::array<uint8_t,8> presetReply{};
  size_t presetReplySize = 0;
  uint8_t* bytes = nullptr;
  int panel = 0, pcm = 0, milliseconds = 0, flashSize = 0;
  int64_t generated = 0;
  uint8_t midiStatus=0, midiFirst=0;
  bool haveMidiFirst=false;
  bool afterImages=false, restoreAfterImages=false, afterImagesPreset=false, wobblePreset=true;

  ~RfmPlayer() {
    if (linker) wasmtime_linker_delete(linker);
    if (module) wasmtime_module_delete(module);
    if (store) wasmtime_store_delete(store);
    if (engine) wasm_engine_delete(engine);
  }

  static void check(wasmtime_error_t* error, wasm_trap_t* trap = nullptr) {
    if (!error && !trap) return;
    wasm_name_t message{};
    if (error) {
      wasmtime_error_message(error, &message);
      wasmtime_error_delete(error);
    } else {
      wasm_trap_message(trap, &message);
      wasm_trap_delete(trap);
    }
    std::string text(message.data, message.size);
    wasm_name_delete(&message);
    throw std::runtime_error(text);
  }

  wasmtime_extern_t exported(const char* name, wasmtime_extern_kind_t kind) {
    wasmtime_extern_t result{};
    if (!wasmtime_instance_export_get(context, &instance, name, std::strlen(name), &result)
        || result.kind != kind) throw std::runtime_error(std::string("Missing export ") + name);
    return result;
  }

  wasmtime_func_t fn(const char* name) { return exported(name, WASMTIME_EXTERN_FUNC).of.func; }

  int call(wasmtime_func_t& function, std::initializer_list<int> arguments = {}, bool result = false) {
    wasmtime_val_t args[4]{};
    size_t count = 0;
    for (int value : arguments) {
      args[count].kind = WASMTIME_I32;
      args[count++].of.i32 = value;
    }
    wasmtime_val_t output{};
    wasm_trap_t* trap = nullptr;
    auto* error = wasmtime_func_call(context, &function, args, count,
                                     result ? &output : nullptr, result ? 1 : 0, &trap);
    check(error, trap);
    return output.of.i32;
  }

  int call(const char* name, std::initializer_list<int> arguments = {}, bool result = false) {
    auto function = fn(name);
    return call(function, arguments, result);
  }

  int get(int offset) const {
    int result;
    std::memcpy(&result, bytes + offset, sizeof(result));
    return result;
  }

  void set(int offset, int value) { std::memcpy(bytes + offset, &value, sizeof(value)); }

  void boot(const std::string& path, bool selectAfterImages = false,
            const std::vector<uint8_t>& sectors = {}, bool selectWobble = true,
            const std::vector<uint8_t>& hostFlash = {}, bool selectAfterImagesPreset = true) {
    wobblePreset=selectWobble;
    afterImages=selectAfterImages;
    afterImagesPreset=afterImages && selectAfterImagesPreset;
    restoreAfterImages = afterImages && !sectors.empty();
    std::ifstream file(path, std::ios::binary);
    std::vector<uint8_t> code((std::istreambuf_iterator<char>(file)), {});
    if (code.empty()) throw std::runtime_error("Clipper RFM1 file missing");
    engine = wasm_engine_new();
    check(wasmtime_module_new(engine, code.data(), code.size(), &module));
    store = wasmtime_store_new(engine, nullptr, nullptr);
    context = wasmtime_store_context(store);
    check(wasmtime_context_set_wasi(context, wasi_config_new()));
    linker = wasmtime_linker_new(engine);
    check(wasmtime_linker_define_wasi(linker));
    wasm_trap_t* trap = nullptr;
    auto* error = wasmtime_linker_instantiate(linker, context, module, &instance, &trap);
    check(error, trap);
    memory = exported("memory", WASMTIME_EXTERN_MEMORY).of.memory;
    bytes = wasmtime_memory_data(context, &memory);
    call("_initialize");
    if (call("rfm1_version", {}, true) != 1) throw std::runtime_error("Unsupported RFM1 version");
    for (int i = 0; i < int(layout.size()); i++) layout[i] = call("rfm1_layout", {i}, true);
    const auto descriptor = call("rfm1_get", {6}, true);
    if (!descriptor) throw std::runtime_error("Unsupported firmware ABI");
    panel = get(descriptor + layout[30]);
    const char staged[] = "fm1core:staged";
    const auto address = call("rfm1_alloc", {int(sizeof staged)}, true);
    std::memcpy(bytes + address, staged, sizeof staged);
    flashSize = get(descriptor + layout[26]);
    if (!hostFlash.empty()) {
      if (flashSize <= 0 || hostFlash.size() != size_t(flashSize))
        throw std::runtime_error("Host flash image has the wrong size");
      const int flash = call("rfm1_alloc", {flashSize}, true);
      if (!flash) throw std::runtime_error("Could not allocate host flash image");
      bytes = wasmtime_memory_data(context, &memory);
      std::memcpy(bytes + flash, hostFlash.data(), hostFlash.size());
      const bool stagedFlash = call("rfm1_flash_stage", {flash, flashSize}, true);
      call("rfm1_free", {flash});
      if (!stagedFlash) throw std::runtime_error("Host refused flash image");
    } else if (restoreAfterImages) {
      if (flashSize != 1024*1024 || sectors.size()%4100)
        throw std::runtime_error("Unsupported After Images save format");
      const int flash=call("rfm1_alloc",{flashSize},true);
      if (!flash) throw std::runtime_error("Could not allocate After Images save");
      std::memset(bytes+flash,255,flashSize);
      for (size_t i=0;i<sectors.size();i+=4100) {
        uint32_t offset;
        std::memcpy(&offset,sectors.data()+i,4);
        if (offset%4096 || offset>uint32_t(flashSize-4096))
          throw std::runtime_error("After Images save sector out of range");
        std::memcpy(bytes+flash+offset,sectors.data()+i+4,4096);
      }
      if (!call("rfm1_flash_stage",{flash,flashSize},true))
        throw std::runtime_error("Host refused After Images save");
      call("rfm1_free",{flash});
    } else call("rfm1_flash_stage", {0,0}, true);
    call("rfm1_options", {address,0,0,1});
    call("rfm1_boot_options", {-1,0,-1}, true);
    bytes[panel + layout[16]] = 2;
    call("rfm1_init", {0});
    set(panel + layout[6], 768);
    pcm = call("rfm1_alloc", {512}, true);
    tick = fn("rfm1_tick"); frame = fn("rfm1_frame"); idle = fn("rfm1_idle");
    audio = fn("rfm1_audio"); midi = fn("rfm1_midi_in");
    for (int i = 0; i < 350; i++) block();
  }

  std::vector<uint8_t> snapshotFlash() {
    wasmtime_extern_t rackSync{};
    const bool hasRackSync = wasmtime_instance_export_get(context, &instance,
        "rfm1_rack_sync", sizeof("rfm1_rack_sync") - 1, &rackSync)
        && rackSync.kind == WASMTIME_EXTERN_FUNC;
    if (hasRackSync) {
      if (!call(rackSync.of.func, {}, true))
        throw std::runtime_error("Host firmware could not capture pending pattern edits");
    } else {
      call("rfm1_flash_sync", {}, true);
    }
    const auto address = uint32_t(call("rfm1_flash", {}, true));
    const auto memorySize = wasmtime_memory_data_size(context, &memory);
    if (!address || flashSize <= 0 || address > memorySize || size_t(flashSize) > memorySize - address)
      throw std::runtime_error("Host returned an invalid flash image");
    bytes = wasmtime_memory_data(context, &memory);
    return {bytes + address, bytes + address + flashSize};
  }

  void turn(int role, int delta) {
    const int id = bytes[panel + layout[14] + role];
    const int dir = int8_t(bytes[panel + layout[15] + role]);
    const int address = panel + layout[5] + 4 * id;
    set(address, get(address) + delta * dir);
  }

  void midiByte(uint8_t value) {
    if (value >= 0xf8) {
      call(midi,{0x0f | (value << 8)},true);
      return;
    }
    if (value & 0x80) {
      midiStatus=value < 0xf0 ? value : 0;
      haveMidiFirst=false;
      return;
    }
    if (!midiStatus) return;
    const int kind=midiStatus >> 4;
    if (kind==12 || kind==13) {
      call(midi,{kind | (midiStatus << 8) | (value << 16)},true);
    } else if (!haveMidiFirst) {
      midiFirst=value;
      haveMidiFirst=true;
    } else {
      call(midi,{kind | (midiStatus << 8) | (midiFirst << 16) | (value << 24)},true);
      haveMidiFirst=false;
    }
  }

  bool sendPresetCommand(uint8_t engine, uint8_t preset) {
    // Felucca-family editor command 8 in USB-MIDI SysEx packets.
    presetReplySize = 0;
    return call(midi, {0x467df004}, true) &&
           call(midi, {0x00084c04 | (int(engine) << 24)}, true) &&
           call(midi, {0x00f70006 | (int(preset) << 8)}, true);
  }

  std::array<int,2> readPresetReply() {
    auto take = fn("rfm1_midi_out_take");
    for (int packetCount = 0; packetCount < 128 && call(take, {pcm}, true); ++packetCount) {
      const uint32_t packet = get(pcm);
      const unsigned code = packet & 15;
      const unsigned count = code == 4 ? 3 : code >= 5 && code <= 7 ? code - 4 : 0;
      for (unsigned i = 0; i < count; ++i) {
        const auto value = uint8_t(packet >> ((i + 1) * 8));
        if (value == 0xf0) presetReplySize = 0;
        if (presetReplySize < presetReply.size())
          presetReply[presetReplySize++] = value;
        if (value == 0xf7) {
          const bool match = presetReplySize == 8 && presetReply[0] == 0xf0 &&
              presetReply[1] == 0x7d && presetReply[2] == 0x46 && presetReply[3] == 0x4c &&
              presetReply[4] == 8 && presetReply[7] == 0xf7;
          presetReplySize = 0;
          if (match)
            return {presetReply[5],presetReply[6]};
        }
      }
    }
    return {-1,-1};
  }

  void button(int id,bool down) {
    if (id<0 || id>=14) return;
    const auto offset=panel+layout[2];
    const int mask=1<<id;
    set(offset,down ? get(offset)|mask : get(offset)&~mask);
  }

  void display(uint16_t* out) const {
    const auto* lcd=bytes+panel+layout[11];
    for (int i=0;i<57600;i++) out[i]=(uint16_t(lcd[i*2])<<8)|lcd[i*2+1];
  }

  void block() {
    generated += 128;
    const auto until = int(generated * 1000 / 44100);
    while (milliseconds <= until) {
      const int ms = milliseconds++;
      if (afterImagesPreset && !restoreAfterImages) {
        if (ms==300 || ms==450) set(panel+layout[2], 1 << (ms==300 ? 12 : 6));
        if (ms==390 || ms==540) set(panel+layout[2], 0);
        if (ms==650) turn(3,28);
      } else if (wobblePreset && ms == 600) turn(2, -44);
      call(tick, {ms});
      call(ms % 15 ? idle : frame);
    }
    call(audio, {pcm,128});
  }

  std::array<float,2> sample(int index) const {
    int16_t values[2];
    std::memcpy(values, bytes+pcm+index*4, sizeof values);
    return {values[0] / 32768.f, values[1] / 32768.f};
  }
};

