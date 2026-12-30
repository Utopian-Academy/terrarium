// Project save/restore check for the compiled CLAP and VST3 modules, on
// Linux, macOS and Windows. No DAW, editor, audio device or SDK needed.
//
//   terrarium-state-roundtrip-check clap <binary> [--write-state FILE | --read-state FILE]
//   terrarium-state-roundtrip-check vst3 <binary> [--write-state FILE | --read-state FILE]
//
// A host may hand saved state back in pieces of any size. Every setting must
// come back identical whichever sizes it chooses, so each fixture is restored
// once per possible piece size, in uneven pieces, and in one read. A fresh
// plugin instance is used every time so nothing is right by accident.
#include "clap/entry.h"
#include "clap/plugin-factory.h"
#include "clap/ext/params.h"
#include "clap/ext/state.h"
#include "travesty/factory.h"
#include "travesty/component.h"
#include "travesty/audio_processor.h"
#include "travesty/edit_controller.h"
#include "travesty/bstream.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
#ifdef _WIN32
# define NOMINMAX
# include <windows.h>
#else
# include <dlfcn.h>
#endif

namespace {

[[noreturn]] void die(const std::string& why) {
  std::fprintf(stderr, "FAIL state round trip: %s\n", why.c_str());
  std::exit(1);
}
void require(bool ok, const std::string& why) { if (!ok) die(why); }

struct Library {
#ifdef _WIN32
  HMODULE handle = nullptr;
  explicit Library(const char* path) : handle(LoadLibraryA(path)) {
    require(handle, std::string("cannot load ") + path + ", error " + std::to_string(GetLastError()));
  }
  void* find(const char* name) { return reinterpret_cast<void*>(GetProcAddress(handle, name)); }
#else
  void* handle = nullptr;
  explicit Library(const char* path) : handle(dlopen(path, RTLD_NOW | RTLD_LOCAL)) {
    require(handle, handle ? "" : dlerror());
  }
  void* find(const char* name) { return dlsym(handle, name); }
#endif
};

constexpr size_t kSettings = 11;
using Values = std::array<double, kSettings>;
const char* const kNames[kSettings] = {
  "Sim speed", "Biome", "Chaos", "Rain chance", "Spawn chance", "Mutation",
  "Drift", "Note length", "Hold chance", "Root key", "Scale"};

struct Fixture { const char* name; Values values; };
const Fixture kFixtures[] = {
  {"every setting changed", {30, 2, 1.25, .5, 1.5, .75, 1.25, 1.5, .25, 7, 1}},
  {"uneven decimals",       {17, 8, 1.337, .123456, 1.98765, .0421, .3333333, 2.41421, .0618034, 11, 6}},
  {"lowest values",         {1, 0, 0, 0, 0, 0, 0, .1, 0, 0, 0}},
  {"highest values",        {30, 8, 2, 2, 2, 2, 2, 2.5, .5, 11, 6}},
};

// The piece sizes a host hands back: fixed, or a repeating uneven pattern.
struct Pieces {
  std::string name;
  std::vector<size_t> sizes;
  size_t next = 0;
  size_t take(size_t wanted) {
    if (sizes.empty()) return wanted;
    return std::min(wanted, sizes[next++ % sizes.size()]);
  }
};
std::vector<Pieces> allPieces(size_t bytes) {
  std::vector<Pieces> out{{"one read", {}}};
  for (size_t n = 1; n <= bytes; ++n) out.push_back({"pieces of " + std::to_string(n), {n}});
  out.push_back({"uneven pieces", {1, 13, 2, 7, 64, 3, 29}});
  return out;
}

struct Blob {
  std::vector<char> bytes;
  size_t pos = 0;
  Pieces pieces;
  size_t read(void* to, size_t wanted) {
    const size_t n = std::min(pieces.take(wanted), bytes.size() - pos);
    if (n) std::memcpy(to, bytes.data() + pos, n);
    pos += n;
    return n;
  }
  // Partial writes are legal too: accept at most 7 bytes at a time.
  size_t write(const void* from, size_t offered) {
    const size_t n = std::min<size_t>(offered, 7);
    const char* p = static_cast<const char*>(from);
    bytes.insert(bytes.end(), p, p + n);
    return n;
  }
};

// One live plugin instance, whatever its format.
struct Instance {
  virtual ~Instance() = default;
  virtual void set(const Values&) = 0;
  virtual Values get() = 0;
  virtual std::vector<char> save() = 0;
  virtual bool load(const std::vector<char>&, const Pieces&) = 0;
  virtual void process() = 0;
};

// ---- CLAP ---------------------------------------------------------------
int64_t CLAP_ABI clapWrite(const clap_ostream_t* s, const void* p, uint64_t n) {
  return static_cast<int64_t>(static_cast<Blob*>(s->ctx)->write(p, static_cast<size_t>(n)));
}
int64_t CLAP_ABI clapRead(const clap_istream_t* s, void* p, uint64_t n) {
  return static_cast<int64_t>(static_cast<Blob*>(s->ctx)->read(p, static_cast<size_t>(n)));
}
const void* CLAP_ABI clapHostExt(const clap_host_t*, const char*) { return nullptr; }
void CLAP_ABI clapHostNoop(const clap_host_t*) {}
const clap_host_t kClapHost{CLAP_VERSION, nullptr, "Terrarium state check", "Utopian Academy", "", "1",
                            clapHostExt, clapHostNoop, clapHostNoop, clapHostNoop};

using ClapEvents = std::vector<clap_event_param_value_t>;
uint32_t CLAP_ABI clapCount(const clap_input_events_t* e) {
  return static_cast<uint32_t>(static_cast<const ClapEvents*>(e->ctx)->size());
}
const clap_event_header_t* CLAP_ABI clapGet(const clap_input_events_t* e, uint32_t i) {
  return &(*static_cast<const ClapEvents*>(e->ctx))[i].header;
}
bool CLAP_ABI clapPush(const clap_output_events_t*, const clap_event_header_t*) { return true; }

struct ClapInstance final : Instance {
  const clap_plugin_t* p;
  const clap_plugin_params_t* params;
  const clap_plugin_state_t* state;
  std::array<clap_id, kSettings> ids{};
  std::vector<float> left = std::vector<float>(512), right = std::vector<float>(512);

  explicit ClapInstance(const clap_plugin_factory_t* f)
      : p(f->create_plugin(f, &kClapHost, f->get_plugin_descriptor(f, 0)->id)) {
    require(p && p->init(p), "CLAP init");
    params = static_cast<const clap_plugin_params_t*>(p->get_extension(p, CLAP_EXT_PARAMS));
    state = static_cast<const clap_plugin_state_t*>(p->get_extension(p, CLAP_EXT_STATE));
    require(params && state, "CLAP params/state extensions");
    for (size_t i = 0; i < kSettings; ++i) {
      bool found = false;
      for (uint32_t n = 0; n < params->count(p); ++n) {
        clap_param_info_t info{};
        require(params->get_info(p, n, &info), "CLAP parameter info");
        if (!std::strcmp(info.name, kNames[i])) { ids[i] = info.id; found = true; }
      }
      require(found, std::string("CLAP parameter ") + kNames[i]);
    }
  }
  ~ClapInstance() override { p->destroy(p); }
  void set(const Values& v) override {
    ClapEvents events(kSettings);
    for (size_t i = 0; i < kSettings; ++i) {
      auto& e = events[i];
      e = {};
      e.header.size = sizeof(e);
      e.header.type = CLAP_EVENT_PARAM_VALUE;
      e.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
      e.param_id = ids[i];
      e.note_id = e.port_index = e.channel = e.key = -1;
      e.value = v[i];
    }
    const clap_input_events_t in{&events, clapCount, clapGet};
    const clap_output_events_t out{nullptr, clapPush};
    params->flush(p, &in, &out);
  }
  Values get() override {
    Values v{};
    for (size_t i = 0; i < kSettings; ++i)
      require(params->get_value(p, ids[i], &v[i]), "CLAP get value");
    return v;
  }
  std::vector<char> save() override {
    Blob b;
    const clap_ostream_t out{&b, clapWrite};
    require(state->save(p, &out) && !b.bytes.empty(), "CLAP save");
    return b.bytes;
  }
  bool load(const std::vector<char>& bytes, const Pieces& pieces) override {
    Blob b{bytes, 0, pieces};
    const clap_istream_t in{&b, clapRead};
    return state->load(p, &in);
  }
  void process() override {
    require(p->activate(p, 48000, 512, 512) && p->start_processing(p), "CLAP activate");
    float* channels[2] = {left.data(), right.data()};
    clap_audio_buffer_t audio{};
    audio.data32 = channels;
    audio.channel_count = 2;
    ClapEvents none;
    const clap_input_events_t in{&none, clapCount, clapGet};
    const clap_output_events_t out{nullptr, clapPush};
    clap_process_t block{};
    block.frames_count = 512;
    block.audio_outputs = &audio;
    block.audio_outputs_count = 1;
    block.in_events = &in;
    block.out_events = &out;
    for (int i = 0; i < 4; ++i) {
      block.steady_time = i * 512;
      require(p->process(p, &block) != CLAP_PROCESS_ERROR, "CLAP process");
    }
    p->stop_processing(p);
    p->deactivate(p);
  }
};

// ---- VST3 ---------------------------------------------------------------
v3_result V3_API v3Query(void*, const v3_tuid, void** o) { *o = nullptr; return V3_NO_INTERFACE; }
uint32_t V3_API v3Ref(void*) { return 1; }

struct V3Stream {  // COM layout: the vtable pointer comes first
  const v3_bstream_cpp* vtable;
  Blob blob;
};
Blob& v3Blob(void* self) { return static_cast<V3Stream*>(self)->blob; }
v3_result V3_API v3Read(void* self, void* p, int32_t n, int32_t* got) {
  const size_t done = v3Blob(self).read(p, static_cast<size_t>(std::max(0, n)));
  if (got) *got = static_cast<int32_t>(done);
  return V3_OK;
}
v3_result V3_API v3Write(void* self, void* p, int32_t n, int32_t* done) {
  const size_t wrote = v3Blob(self).write(p, static_cast<size_t>(std::max(0, n)));
  if (done) *done = static_cast<int32_t>(wrote);
  return V3_OK;
}
v3_result V3_API v3Seek(void* self, int64_t off, int32_t mode, int64_t* out) {
  Blob& b = v3Blob(self);
  const int64_t base = mode == V3_SEEK_CUR ? int64_t(b.pos) : mode == V3_SEEK_END ? int64_t(b.bytes.size()) : 0;
  if (base + off < 0 || base + off > int64_t(b.bytes.size())) return V3_INVALID_ARG;
  b.pos = static_cast<size_t>(base + off);
  if (out) *out = int64_t(b.pos);
  return V3_OK;
}
v3_result V3_API v3Tell(void* self, int64_t* out) { *out = int64_t(v3Blob(self).pos); return V3_OK; }
v3_bstream_cpp makeStreamVtable() {
  v3_bstream_cpp t{};
  t.query_interface = v3Query; t.ref = v3Ref; t.unref = v3Ref;
  t.stream.read = v3Read; t.stream.write = v3Write; t.stream.seek = v3Seek; t.stream.tell = v3Tell;
  return t;
}
const v3_bstream_cpp kStreamVtable = makeStreamVtable();

struct V3Queue {
  const v3_param_value_queue_cpp* vtable;
  v3_param_id id;
  double value;
};
v3_param_id V3_API v3QueueId(void* s) { return static_cast<V3Queue*>(s)->id; }
int32_t V3_API v3QueuePoints(void*) { return 1; }
v3_result V3_API v3QueueGet(void* s, int32_t, int32_t* offset, double* value) {
  *offset = 0; *value = static_cast<V3Queue*>(s)->value; return V3_OK;
}
v3_result V3_API v3QueueAdd(void*, int32_t, double, int32_t* i) { if (i) *i = 0; return V3_OK; }
v3_param_value_queue_cpp makeQueueVtable() {
  v3_param_value_queue_cpp t{};
  t.query_interface = v3Query; t.ref = v3Ref; t.unref = v3Ref;
  t.queue.get_param_id = v3QueueId; t.queue.get_point_count = v3QueuePoints;
  t.queue.get_point = v3QueueGet; t.queue.add_point = v3QueueAdd;
  return t;
}
const v3_param_value_queue_cpp kQueueVtable = makeQueueVtable();

struct V3Changes {
  const v3_param_changes_cpp* vtable;
  std::vector<V3Queue> queues;
  V3Queue sink;
};
int32_t V3_API v3ChangeCount(void* s) { return int32_t(static_cast<V3Changes*>(s)->queues.size()); }
v3_param_value_queue** V3_API v3ChangeGet(void* s, int32_t i) {
  return reinterpret_cast<v3_param_value_queue**>(&static_cast<V3Changes*>(s)->queues[size_t(i)]);
}
v3_param_value_queue** V3_API v3ChangeAdd(void* s, const v3_param_id* id, int32_t* i) {
  auto& c = *static_cast<V3Changes*>(s);
  c.sink = {&kQueueVtable, *id, 0};
  if (i) *i = 0;
  return reinterpret_cast<v3_param_value_queue**>(&c.sink);
}
v3_param_changes_cpp makeChangesVtable() {
  v3_param_changes_cpp t{};
  t.query_interface = v3Query; t.ref = v3Ref; t.unref = v3Ref;
  t.changes.get_param_count = v3ChangeCount; t.changes.get_param_data = v3ChangeGet;
  t.changes.add_param_data = v3ChangeAdd;
  return t;
}
const v3_param_changes_cpp kChangesVtable = makeChangesVtable();

struct Vst3Instance final : Instance {
  v3_component** comp = nullptr;
  v3_edit_controller** ctrl = nullptr;
  v3_audio_processor** proc = nullptr;
  std::array<v3_param_id, kSettings> ids{};
  std::vector<float> left = std::vector<float>(512), right = std::vector<float>(512);

  explicit Vst3Instance(v3_plugin_factory** f) {
    v3_class_info info{};
    bool found = false;
    for (int32_t i = 0; i < v3_cpp_obj(f)->num_classes(f) && !found; ++i)
      found = v3_cpp_obj(f)->get_class_info(f, i, &info) == V3_OK &&
              !std::strcmp(info.category, "Audio Module Class");
    require(found, "VST3 audio class");
    require(v3_cpp_obj(f)->create_instance(f, info.class_id, v3_component_iid, reinterpret_cast<void**>(&comp)) == V3_OK && comp,
            "VST3 component");
    require(v3_cpp_obj_initialize(comp, nullptr) == V3_OK, "VST3 component initialise");
    v3_tuid cid{};
    require(v3_cpp_obj(comp)->get_controller_class_id(comp, cid) == V3_OK, "VST3 controller id");
    require(v3_cpp_obj(f)->create_instance(f, cid, v3_edit_controller_iid, reinterpret_cast<void**>(&ctrl)) == V3_OK && ctrl,
            "VST3 controller");
    require(v3_cpp_obj_initialize(ctrl, nullptr) == V3_OK, "VST3 controller initialise");
    require(v3_cpp_obj_query_interface(comp, v3_audio_processor_iid, &proc) == V3_OK && proc, "VST3 processor");
    v3_speaker_arrangement stereo = V3_SPEAKER_L | V3_SPEAKER_R;
    require(v3_cpp_obj(proc)->set_bus_arrangements(proc, nullptr, 0, &stereo, 1) == V3_OK, "VST3 stereo output");
    v3_cpp_obj(comp)->activate_bus(comp, V3_AUDIO, V3_OUTPUT, 0, true);
    for (size_t i = 0; i < kSettings; ++i) {
      bool got = false;
      for (int32_t n = 0; n < v3_cpp_obj(ctrl)->get_parameter_count(ctrl); ++n) {
        v3_param_info param{};
        require(v3_cpp_obj(ctrl)->get_parameter_info(ctrl, n, &param) == V3_OK, "VST3 parameter info");
        const char* want = kNames[i];
        const int16_t* have = param.title;
        while (*want && *have == *want) { ++want; ++have; }
        if (!*want && !*have) { ids[i] = param.param_id; got = true; }
      }
      require(got, std::string("VST3 parameter ") + kNames[i]);
    }
  }
  ~Vst3Instance() override {
    v3_cpp_obj_unref(proc);
    v3_cpp_obj_terminate(ctrl);
    v3_cpp_obj_unref(ctrl);
    v3_cpp_obj_terminate(comp);
    v3_cpp_obj_unref(comp);
  }
  void run(std::vector<V3Queue> queues, int blocks) {
    v3_process_setup setup{V3_REALTIME, V3_SAMPLE_32, 512, 48000.};
    require(v3_cpp_obj(proc)->setup_processing(proc, &setup) == V3_OK &&
            v3_cpp_obj(comp)->set_active(comp, true) == V3_OK &&
            v3_cpp_obj(proc)->set_processing(proc, true) == V3_OK, "VST3 activate");
    float* channels[2] = {left.data(), right.data()};
    v3_audio_bus_buffers audio{};
    audio.num_channels = 2;
    audio.channel_buffers_32 = channels;
    V3Changes in{&kChangesVtable, std::move(queues), {}}, out{&kChangesVtable, {}, {}};
    v3_process_data data{};
    data.process_mode = V3_REALTIME;
    data.symbolic_sample_size = V3_SAMPLE_32;
    data.nframes = 512;
    data.num_output_buses = 1;
    data.outputs = &audio;
    data.input_params = reinterpret_cast<v3_param_changes**>(&in);
    data.output_params = reinterpret_cast<v3_param_changes**>(&out);
    for (int i = 0; i < blocks; ++i) {
      require(v3_cpp_obj(proc)->process(proc, &data) == V3_OK, "VST3 process");
      in.queues.clear();
    }
    v3_cpp_obj(proc)->set_processing(proc, false);
    v3_cpp_obj(comp)->set_active(comp, false);
  }
  void set(const Values& v) override {
    std::vector<V3Queue> queues;
    for (size_t i = 0; i < kSettings; ++i)
      queues.push_back({&kQueueVtable, ids[i], v3_cpp_obj(ctrl)->plain_parameter_to_normalised(ctrl, ids[i], v[i])});
    run(std::move(queues), 1);
  }
  // What the host shows. save() reads what the sound engine really holds.
  Values get() override {
    Values v{};
    for (size_t i = 0; i < kSettings; ++i)
      v[i] = v3_cpp_obj(ctrl)->normalised_parameter_to_plain(ctrl, ids[i],
                 v3_cpp_obj(ctrl)->get_parameter_normalised(ctrl, ids[i]));
    return v;
  }
  std::vector<char> save() override {
    V3Stream s{&kStreamVtable, {}};
    require(v3_cpp_obj(comp)->get_state(comp, reinterpret_cast<v3_bstream**>(&s)) == V3_OK && !s.blob.bytes.empty(), "VST3 save");
    return s.blob.bytes;
  }
  // The same order a host uses: component first, then the controller.
  bool load(const std::vector<char>& bytes, const Pieces& pieces) override {
    V3Stream a{&kStreamVtable, {bytes, 0, pieces}}, b{&kStreamVtable, {bytes, 0, pieces}};
    const bool first = v3_cpp_obj(comp)->set_state(comp, reinterpret_cast<v3_bstream**>(&a)) == V3_OK;
    const bool second = v3_cpp_obj(ctrl)->set_component_state(ctrl, reinterpret_cast<v3_bstream**>(&b)) == V3_OK;
    return first && second;
  }
  void process() override { run({}, 4); }
};

bool same(double a, double b) { return std::fabs(a - b) <= 2e-6; }

// Returns the settings that differ, by name; empty when all eleven match.
std::string differences(const Values& got, const Values& want) {
  std::string out;
  for (size_t i = 0; i < kSettings; ++i)
    if (!same(got[i], want[i])) {
      char line[128];
      std::snprintf(line, sizeof(line), "%s%s %g instead of %g", out.empty() ? "" : ", ", kNames[i], got[i], want[i]);
      out += line;
    }
  return out;
}

std::vector<char> readFile(const char* path) {
  FILE* f = std::fopen(path, "rb");
  require(f, std::string("cannot open ") + path);
  std::vector<char> out;
  char buffer[4096];
  for (size_t n; (n = std::fread(buffer, 1, sizeof(buffer), f)) > 0;) out.insert(out.end(), buffer, buffer + n);
  std::fclose(f);
  return out;
}

using Make = std::function<Instance*()>;

int restoreEveryWay(const Make& make, const char* name, const std::vector<char>& bytes, const Values& want) {
  int failed = 0, tried = 0;
  std::string first;
  for (const Pieces& pieces : allPieces(bytes.size())) {
    ++tried;
    Instance& fresh = *make();
    std::string wrong;
    if (!fresh.load(bytes, pieces)) wrong = "load refused";
    if (wrong.empty()) wrong = differences(fresh.get(), want);
    if (wrong.empty() && fresh.save() != bytes) wrong = "saving again gives different data";
    if (wrong.empty()) {
      fresh.process();
      wrong = differences(fresh.get(), want);
      if (wrong.empty() && fresh.save() != bytes) wrong = "settings changed once playing";
    }
    delete &fresh;
    if (!wrong.empty()) {
      ++failed;
      if (first.empty()) first = pieces.name + ": " + wrong;
    }
  }
  std::printf("%s  %-22s %3d of %3d ways of reading %zu bytes\n", failed ? "FAIL" : "PASS", name,
              tried - failed, tried, bytes.size());
  if (failed) std::printf("      %s\n", first.c_str());
  return failed;
}

// A damaged project may be refused, but never opened with settings missing
// while the host is told everything is fine.
int refuseCutShort(const Make& make, const std::vector<char>& bytes, const Values& want) {
  int silent = 0;
  for (size_t n = 0; n < bytes.size(); ++n) {
    Instance* fresh = make();
    const std::vector<char> part(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(n));
    if (fresh->load(part, Pieces{"one read", {}}) && !differences(fresh->get(), want).empty()) ++silent;
    delete fresh;
  }
  std::printf("%s  %-22s %3d of %3zu lengths wrongly reported as good\n", silent ? "FAIL" : "PASS",
              "cut short", silent, bytes.size());
  return silent;
}

}  // namespace

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  require(argc == 3 || argc == 5, "usage: clap|vst3 <binary> [--write-state FILE | --read-state FILE]");
  const std::string format = argv[1];
  Library library(argv[2]);
  Make make;
  std::function<void()> close = [] {};
  if (format == "clap") {
    auto* entry = static_cast<const clap_plugin_entry_t*>(library.find("clap_entry"));
    require(entry && entry->init(argv[2]), "CLAP entry");
    auto* factory = static_cast<const clap_plugin_factory_t*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    require(factory && factory->get_plugin_count(factory) == 1, "CLAP factory");
    make = [factory]() -> Instance* { return new ClapInstance(factory); };
    close = [entry] { entry->deinit(); };
  } else {
    require(format == "vst3", "format must be clap or vst3");
#if defined(_WIN32)
    if (auto enter = reinterpret_cast<bool (*)()>(library.find("InitDll"))) require(enter(), "InitDll");
    auto leave = reinterpret_cast<bool (*)()>(library.find("ExitDll"));
#elif defined(__APPLE__)
    if (auto enter = reinterpret_cast<bool (*)(void*)>(library.find("bundleEntry"))) require(enter(nullptr), "bundleEntry");
    auto leave = reinterpret_cast<bool (*)()>(library.find("bundleExit"));
#else
    if (auto enter = reinterpret_cast<bool (*)(void*)>(library.find("ModuleEntry"))) require(enter(library.handle), "ModuleEntry");
    auto leave = reinterpret_cast<bool (*)()>(library.find("ModuleExit"));
#endif
    auto get = reinterpret_cast<const void* (V3_API*)()>(library.find("GetPluginFactory"));
    require(get, "GetPluginFactory");
    auto** factory = static_cast<v3_plugin_factory**>(const_cast<void*>(get()));
    require(factory, "VST3 factory");
    make = [factory]() -> Instance* { return new Vst3Instance(factory); };
    close = [factory, leave] { v3_cpp_obj_unref(factory); if (leave) leave(); };
  }

  int failed = 0;
  if (argc == 5 && !std::strcmp(argv[3], "--read-state")) {
    // A project saved by another build (see tools/fixtures): the first fixture.
    failed = restoreEveryWay(make, "older project", readFile(argv[4]), kFixtures[0].values);
  } else {
    for (const Fixture& fixture : kFixtures) {
      Instance* source = make();
      source->set(fixture.values);
      const std::vector<char> bytes = source->save();
      delete source;
      if (argc == 5) {
        require(!std::strcmp(argv[3], "--write-state"), "unknown option");
        FILE* f = std::fopen(argv[4], "wb");
        require(f && std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size() && !std::fclose(f), "write state");
        std::printf("wrote %zu bytes: %s\n", bytes.size(), fixture.name);
        break;
      }
      failed += restoreEveryWay(make, fixture.name, bytes, fixture.values);
      if (&fixture == kFixtures) failed += refuseCutShort(make, bytes, fixture.values);
    }
  }
  close();
  if (failed) die(format + ": " + std::to_string(failed) + " problems");
  std::printf("PASS %s project state\n", format.c_str());
  return 0;
}
