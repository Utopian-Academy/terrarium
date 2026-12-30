// Terrarium as a plugin (CLAP / VST3 / LV2, via DPF): a MIDI generator that
// runs the ecosystem simulation on a sample clock inside the host and emits
// the same notes + CC streams as the standalone app. Route its MIDI output
// to any instrument (Serum, etc.) and MIDI-learn knobs from the mod matrix.
// The editor window shows the living world (see TerrariumUI.cpp) — that's
// the whole point: you watch the vat that's playing your synth.
//
// The plugin loads the same patch file the standalone edits
// (~/.config/terrarium/patch.txt), so you design the matrix in the app with
// its full UI, then perform with the plugin in a host.
//
// DSP controls, MIDI and pixel-renderer caches are instance-owned.
// CLAP editors bind exactly their own frame view through DPF's pointer;
// the legacy editor fallback is single-instrument only.

#include "terrarium_core.hpp"
#include "terrarium_audio.hpp"
#include "terrarium_app.hpp"
#include "terrarium_patch.hpp"
#include "terrarium_pixelview.hpp"

#include "TerrariumShared.hpp"
#include "TerrariumParameterState.hpp"
#include "TerrariumMidiDelivery.hpp"

#include "DistrhoPlugin.hpp"

START_NAMESPACE_DISTRHO

// Queues engine MIDI (via g_midiMirror) for delivery into the host block.
struct HostMidiSink : MidiSink {
  struct Msg { uint8_t status, d1, d2; };
  std::vector<Msg> queue;

  void sendNoteOn(int ch, int note, int vel) override {
    queue.push_back({(uint8_t)(0x90 | (ch & 15)), (uint8_t)(note & 127),
                     (uint8_t)(vel & 127)});
  }
  void sendNoteOff(int ch, int note, int vel) override {
    queue.push_back({(uint8_t)(0x80 | (ch & 15)), (uint8_t)(note & 127),
                     (uint8_t)(vel & 127)});
  }
  void sendCC(int ch, int cc, int val) override {
    queue.push_back({(uint8_t)(0xB0 | (ch & 15)), (uint8_t)(cc & 127),
                     (uint8_t)(val & 127)});
  }
};

class TerrariumPlugin : public Plugin {
public:
  TerrariumPlugin() : Plugin(kParamCount, 0, 0) {
    TerrariumCoreScope coreScope(coreState_);
    TerrariumAudioScope audioScope(audioState_);
    // Share the standalone's patch: mod matrix, chaos weights, voices, mixer.
    int rk = 0, st = (int)SCALE_PENTATONIC;
    loadPatch(defaultPatchPath(), rk, st);
    hostParams_.set(kParamRootKey,static_cast<float>(rk));
    hostParams_.set(kParamScale,static_cast<float>(st));
    hostParams_.set(kParamChaos,g_alea.chaos);
    hostParams_.set(kParamRainChance,g_alea.rainChance);
    hostParams_.set(kParamSpawnChance,g_alea.spawnChance);
    hostParams_.set(kParamMutation,g_alea.mutationRate);
    hostParams_.set(kParamDrift,g_alea.drift);
    hostParams_.set(kParamNoteLen,g_alea.noteLen);
    hostParams_.set(kParamHoldChance,g_alea.holdChance);

    params_ = makeDefaultMidiParams();
    sink_.queue.reserve(256);
    reseed();
    if (!isDummyInstance()) {
      instanceView_=std::make_shared<TerrariumInstanceView>((size_t)W*H);
      pixelCache_.prepare();
      viewId_=g_terrariumView.registerDsp();
    }
  }

  ~TerrariumPlugin() override {
    if (active_) deactivate();
    if (instanceView_) instanceView_->producerAlive.store(false,std::memory_order_release);
    if (viewId_) g_terrariumView.unregisterDsp(viewId_);
  }

  std::shared_ptr<TerrariumInstanceView> acquireEditorView() const {return instanceView_;}

protected:
  const char* getLabel() const override { return "Terrarium"; }
  const char* getDescription() const override {
    return "Ecosystem simulation MIDI generator: the vat plays your synth.";
  }
  const char* getMaker() const override { return "Utopian Academy"; }
  const char* getLicense() const override { return "ISC"; }
  uint32_t getVersion() const override { return d_version(0, 7, 1); }
  int64_t getUniqueId() const override { return d_cconst('T', 'e', 'r', 'a'); }

  void initParameter(uint32_t index, Parameter& parameter) override {
    parameter.hints = kParameterIsAutomatable;
    switch (index) {
      case kParamTps:
        parameter.name = "Sim speed";
        parameter.symbol = "tps";
        parameter.hints |= kParameterIsInteger;
        parameter.ranges.def = DEFAULT_TPS;
        break;
      case kParamBiome:
        parameter.name = "Biome";
        parameter.symbol = "biome";
        parameter.hints |= kParameterIsInteger;
        parameter.ranges.def = 0.0f;
        break;
      case kParamChaos:
        parameter.name = "Chaos";
        parameter.symbol = "chaos";
        parameter.ranges.def = hostParams_.get(kParamChaos);
        break;
      case kParamRainChance:
        parameter.name = "Rain chance";
        parameter.symbol = "rain";
        parameter.ranges.def = hostParams_.get(kParamRainChance);
        break;
      case kParamSpawnChance:
        parameter.name = "Spawn chance";
        parameter.symbol = "spawn";
        parameter.ranges.def = hostParams_.get(kParamSpawnChance);
        break;
      case kParamMutation:
        parameter.name = "Mutation";
        parameter.symbol = "mutation";
        parameter.ranges.def = hostParams_.get(kParamMutation);
        break;
      case kParamDrift:
        parameter.name = "Drift";
        parameter.symbol = "drift";
        parameter.ranges.def = hostParams_.get(kParamDrift);
        break;
      case kParamNoteLen:
        parameter.name = "Note length";
        parameter.symbol = "notelen";
        parameter.ranges.def = hostParams_.get(kParamNoteLen);
        break;
      case kParamHoldChance:
        parameter.name = "Hold chance";
        parameter.symbol = "hold";
        parameter.ranges.def = hostParams_.get(kParamHoldChance);
        break;
      case kParamRootKey:
        parameter.name = "Root key";
        parameter.symbol = "rootkey";
        parameter.hints |= kParameterIsInteger;
        parameter.ranges.def = hostParams_.get(kParamRootKey);
        break;
      case kParamScale:
        parameter.name = "Scale";
        parameter.symbol = "scale";
        parameter.hints |= kParameterIsInteger;
        parameter.ranges.def = hostParams_.get(kParamScale);
        break;
      case kParamReseed:
        parameter.name = "Reseed";
        parameter.symbol = "reseed";
        parameter.hints |= kParameterIsTrigger;
        parameter.ranges.def = 0.0f;
        break;
    }
    if (index<kParamCount) {
      const auto range=hostParams_.range(index);
      parameter.ranges.min=range.min;
      parameter.ranges.max=range.max;
    }
  }

  float getParameterValue(uint32_t index) const override {
    return hostParams_.get(index);
  }

  void setParameterValue(uint32_t index, float value) override {
    hostParams_.set(index,value);
  }

  void activate() override {
    sink_.enabled = true;
    audioState_.midiMirror = &sink_;
    // Host suspend/reactivate must not advance the vat or restart a partly
    // elapsed simulation tick. Preserve elapsed wall-clock time if the host
    // reconfigures its sample rate while suspended.
    const double rate=getSampleRate();
    if (phaseSampleRate_>0.0 && rate!=phaseSampleRate_)
      samplesUntilTick_ *= rate/phaseSampleRate_;
    phaseSampleRate_=rate;
    active_=true;
  }

  void deactivate() override {
    audioState_.midiMirror = nullptr;
    sink_.enabled = false;
    active_=false;
  }

  void run(const float**, float** outputs, uint32_t frames) override {
    TerrariumCoreScope coreScope(coreState_);
    TerrariumAudioScope audioScope(audioState_);
#if DISTRHO_PLUGIN_NUM_OUTPUTS == 0
    (void)outputs;
#else
    // This plugin makes no sound of its own — outputs stay silent.
    std::memset(outputs[0], 0, sizeof(float) * frames);
    std::memset(outputs[1], 0, sizeof(float) * frames);

#endif
    midiDelivery_.beginBlock(frames,[this](auto frame,auto status,auto d1,auto d2){
      return writeHostMidi(frame,status,d1,d2);
    });
    const double samplesPerTick = getSampleRate() / static_cast<double>(hostParams_.get(kParamTps));
    uint32_t done = 0;
    while (done < frames) {
      if (samplesUntilTick_ <= 0.0) {
        doTick(done);
        samplesUntilTick_ += samplesPerTick;
      }
      const uint32_t step = (uint32_t)std::min(
          (double)(frames - done), std::max(1.0, std::ceil(samplesUntilTick_)));
      samplesUntilTick_ -= (double)step;
      done += step;
    }
  }

private:
  void reseed() {
    seed_ = seed_ * 6364136223846793005ull + 1442695040888963407ull;
    rng_ = Rng((uint32_t)(seed_ >> 32));
    seedWorld(world_, rng_, (Biome)biome_);
    tick_ = 0;
    heldNote_ = heldNote2_ = heldNote3_ = -1;
  }

  void doTick(uint32_t frameOffset) {
    // Read host requests only on the simulation owner thread. Latest biome
    // wins; a trigger plus a biome change causes a single reseed.
    g_alea.chaos=hostParams_.get(kParamChaos);
    g_alea.rainChance=hostParams_.get(kParamRainChance);
    g_alea.spawnChance=hostParams_.get(kParamSpawnChance);
    g_alea.mutationRate=hostParams_.get(kParamMutation);
    g_alea.drift=hostParams_.get(kParamDrift);
    g_alea.noteLen=hostParams_.get(kParamNoteLen);
    g_alea.holdChance=hostParams_.get(kParamHoldChance);
    const int newBiome=static_cast<int>(hostParams_.get(kParamBiome));
    const bool requestedReseed=hostParams_.takeReseed();
    if (newBiome!=biome_ || requestedReseed) {
      biome_=newBiome;
      reseed();
    }
    step(world_, rng_, banner_, tick_);
    tick_ = wrapTick(tick_ + 1);

    updateModPool(world_, tick_, W, H);
    applyModMatrix();
    telemetry_ = collectTelemetry(world_, tick_);
    updateTelemetryParams(params_, telemetry_);

    synthTickMusic(silentSynth_, world_, rng_, tick_, heldNote_, heldNote2_,
                   heldNote3_, static_cast<int>(hostParams_.get(kParamRootKey)),
                   static_cast<ScaleType>(hostParams_.get(kParamScale)), params_);
    g_stepEvents.clear();
    sendModMatrixMidi(sink_);

    // Feed the UI (1px per cell, same renderer as terrarium-pico). Skipped
    // entirely while no editor is open; ~200x200 cheap cells when one is.
    auto* view=instanceView_.get();
    TerrariumViewBridge* frames=nullptr;
    uint32_t owner=0;
    if (view && view->frames.viewers.load(std::memory_order_acquire)>0) {
      frames=&view->frames;
    } else if (viewId_!=0 && g_terrariumView.displayOwner()==viewId_ &&
               g_terrariumView.viewers.load(std::memory_order_acquire)>0) {
      frames=&g_terrariumView;
      owner=viewId_;
    }
    if (frames) {
      PixelviewCacheScope pixelScope(pixelCache_);
      frames->tryPublish([&](std::vector<uint32_t>& px){
        for (int y=0;y<H;++y)for(int x=0;x<W;++x) {
          PixelviewRGB c=pixelviewCellColor(world_,x,y,tick_);
          px[(size_t)y*W+x]=(uint32_t)c.r|((uint32_t)c.g<<8)|
                            ((uint32_t)c.b<<16)|0xFF000000u;
        }
      },tick_,biome_,int(world_.weather.state),owner);
    }

    for (const auto& msg : sink_.queue) {
      midiDelivery_.submit(frameOffset,msg.status,msg.d1,msg.d2,
        [this](auto frame,auto status,auto d1,auto d2){
          return writeHostMidi(frame,status,d1,d2);
        });
    }
    sink_.queue.clear();
  }

  bool writeHostMidi(uint32_t frame,uint8_t status,uint8_t d1,uint8_t d2) {
    MidiEvent ev{};
    ev.frame=frame;ev.size=3;
    ev.data[0]=status;ev.data[1]=d1;ev.data[2]=d2;
    return writeMidiEvent(ev);
  }

  TerrariumMidiDelivery midiDelivery_;
  TerrariumCoreState coreState_;
  TerrariumAudioState audioState_;
  bool active_=false;
  uint32_t viewId_=0;
  std::shared_ptr<TerrariumInstanceView> instanceView_;
  PixelviewCacheState pixelCache_;
  World world_;
  Rng rng_{0xC0FFEEu};
  HostMidiSink sink_;
  SynthOut silentSynth_;  // stub build: never enabled, mirrors to sink
  std::vector<MidiParam> params_;
  TelemetrySnapshot telemetry_{};
  std::string banner_;
  uint64_t seed_ = 0x7E44A21ull;

  TerrariumParameterState hostParams_{BIOME_COUNT,DEFAULT_TPS};
  int biome_ = 0;

  int tick_ = 0;
  int heldNote_ = -1, heldNote2_ = -1, heldNote3_ = -1;
  double samplesUntilTick_ = 0.0;
  double phaseSampleRate_ = 0.0;

  DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TerrariumPlugin)
};

// Called on editor construction with DPF's documented actual Plugin pointer.
// The editor retains only a refcounted pixel view, never the Plugin pointer.
std::shared_ptr<TerrariumInstanceView> acquireTerrariumEditorView(void* instance) {
  if (!instance) return {};
  auto* plugin=dynamic_cast<TerrariumPlugin*>(static_cast<Plugin*>(instance));
  return plugin?plugin->acquireEditorView():nullptr;
}

Plugin* createPlugin() { return new TerrariumPlugin(); }

END_NAMESPACE_DISTRHO
