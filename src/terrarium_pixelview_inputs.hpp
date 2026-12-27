// Frame-coherent Pico render inputs. Non-Pico consumers preprocess to the
// original calls; no plugin or desktop render policy changes.
#pragma once
#include "terrarium_core.hpp"

#if defined(TERRARIUM_PICO_FRAME_INPUTS)
struct PixelviewFrameInputs {
  int tick;
  float brightness, contrast, lift, harmony, swell;
  int bg;
  Daylight daylight;
  SeasonPosition season;
  bool liveSnow;
};
inline thread_local const PixelviewFrameInputs* pixelviewFrameInputs=nullptr;

// Diagnostic-only counters tally real getter invocations, not allocations,
// CPU timing or actual file reads (most getters already throttle disk IO).
#if defined(TERRARIUM_PICO_FRAME_INPUTS_PROBE)
struct PixelviewInputCounts {
  uint64_t brightness=0, contrast=0, lift=0, harmony=0, swell=0, bg=0;
  uint64_t daylight=0, season=0, weather=0;
};
inline thread_local PixelviewInputCounts pixelviewInputCounts;
#define TERRA_INPUT_COUNT(k) (++pixelviewInputCounts.k)
#else
#define TERRA_INPUT_COUNT(k) ((void)0)
#endif
inline float pixelviewRawBrightness(){TERRA_INPUT_COUNT(brightness);return displayBrightness();}
inline float pixelviewRawContrast(){TERRA_INPUT_COUNT(contrast);return displayContrast();}
inline float pixelviewRawLift(){TERRA_INPUT_COUNT(lift);return displayLift();}
inline float pixelviewRawHarmony(){TERRA_INPUT_COUNT(harmony);return displayHarmony();}
inline float pixelviewRawSwell(){TERRA_INPUT_COUNT(swell);return displaySwell();}
inline int pixelviewRawBg(){TERRA_INPUT_COUNT(bg);return displayBgMode();}
inline Daylight pixelviewRawDaylight(int t){TERRA_INPUT_COUNT(daylight);return daylightNow(t);}
inline SeasonPosition pixelviewRawSeason(int t){TERRA_INPUT_COUNT(season);return seasonPositionAt(t);}
inline bool pixelviewRawLiveSnow(){
  if(g_weatherMode!=1)return false;
  TERRA_INPUT_COUNT(weather);return liveWeatherNow().snowing;
}
#undef TERRA_INPUT_COUNT

class PixelviewFrameInputScope {
public:
  explicit PixelviewFrameInputScope(int tick)
      : inputs_{tick,pixelviewRawBrightness(),pixelviewRawContrast(),
                pixelviewRawLift(),pixelviewRawHarmony(),pixelviewRawSwell(),
                pixelviewRawBg(),pixelviewRawDaylight(tick),pixelviewRawSeason(tick),
                pixelviewRawLiveSnow()}, previous_(pixelviewFrameInputs) {
    pixelviewFrameInputs=&inputs_;
  }
  ~PixelviewFrameInputScope(){pixelviewFrameInputs=previous_;}
  PixelviewFrameInputScope(const PixelviewFrameInputScope&)=delete;
  PixelviewFrameInputScope& operator=(const PixelviewFrameInputScope&)=delete;
private:
  const PixelviewFrameInputs inputs_;
  const PixelviewFrameInputs* previous_;
};
inline float pixelviewFrameBrightness(){return pixelviewFrameInputs?pixelviewFrameInputs->brightness:pixelviewRawBrightness();}
inline float pixelviewFrameContrast(){return pixelviewFrameInputs?pixelviewFrameInputs->contrast:pixelviewRawContrast();}
inline float pixelviewFrameLift(){return pixelviewFrameInputs?pixelviewFrameInputs->lift:pixelviewRawLift();}
inline float pixelviewFrameHarmony(){return pixelviewFrameInputs?pixelviewFrameInputs->harmony:pixelviewRawHarmony();}
inline float pixelviewFrameSwell(){return pixelviewFrameInputs?pixelviewFrameInputs->swell:pixelviewRawSwell();}
inline int pixelviewFrameBg(){return pixelviewFrameInputs?pixelviewFrameInputs->bg:pixelviewRawBg();}
inline Daylight pixelviewFrameDaylight(int tick){
  return pixelviewFrameInputs&&pixelviewFrameInputs->tick==tick?pixelviewFrameInputs->daylight:pixelviewRawDaylight(tick);
}
inline SeasonPosition pixelviewFrameSeason(int tick){
  return pixelviewFrameInputs&&pixelviewFrameInputs->tick==tick?pixelviewFrameInputs->season:pixelviewRawSeason(tick);
}
inline bool pixelviewFrameLiveSnow(){return pixelviewFrameInputs?pixelviewFrameInputs->liveSnow:pixelviewRawLiveSnow();}
#else
#define pixelviewFrameBrightness displayBrightness
#define pixelviewFrameContrast displayContrast
#define pixelviewFrameLift displayLift
#define pixelviewFrameHarmony displayHarmony
#define pixelviewFrameSwell displaySwell
#define pixelviewFrameBg displayBgMode
#define pixelviewFrameDaylight daylightNow
#define pixelviewFrameSeason seasonPositionAt
#define pixelviewFrameLiveSnow() (g_weatherMode == 1 && liveWeatherNow().snowing)
#endif
