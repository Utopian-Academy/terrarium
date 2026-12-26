#include "terrarium_render.hpp"

#include "terrarium_ui.hpp"
#include "terrarium_visuals.hpp"

Layout computeLayout(SDL_Renderer* renderer, bool showHud) {
  Layout layout;
  SDL_GetRendererOutputSize(renderer, &layout.screenW, &layout.screenH);
  layout.hudH = showHud ? std::max(40, layout.screenH / 18) : 0;
  layout.simHpx = layout.screenH - layout.hudH;
  return layout;
}

namespace {

struct RenderPassState {
  Season season = SPRING;
  float seasonBlend = 0.0f;
  float seasonLight = 1.0f;
  int viewW = 0;
  int viewH = 0;
};

void renderWorldPass(SDL_Renderer* renderer, const Layout& layout, World& world,
                     GlyphCache& worldGlyphs, int tick,
                     const RenderPassState& frame) {
  const Daylight daylight=daylightNow(tick);
  const auto& motion=visualMotionAt(world,double(tick)*.2);
  for (int y = 0; y < frame.viewH; ++y) {
    int worldY = g_camY + y;
    int y0 = (y * layout.simHpx) / frame.viewH;
    int y1 = ((y + 1) * layout.simHpx) / frame.viewH;
    int cellHeight = std::max(1, y1 - y0);

    for (int x = 0; x < frame.viewW; ++x) {
      int worldX = g_camX + x;
      int x0 = (x * layout.screenW) / frame.viewW;
      int x1 = ((x + 1) * layout.screenW) / frame.viewW;
      int cellWidth = std::max(1, x1 - x0);

      SDL_Rect cellRect{x0, y0, cellWidth, cellHeight};

      RGB bg = baseBgFor(world, worldX, worldY, tick, frame.season,
                         frame.seasonBlend);
      uint8_t cloud = adjustedCloudCoverage(world, worldX, worldY);
      applyCloudShadow(bg, cloud);
      applyDaylight(bg, daylight);

      setColor(renderer, bg.r, bg.g, bg.b);
      SDL_RenderFillRect(renderer, &cellRect);

      char glyph = renderCharAt(world, worldX, worldY, tick);
      if (glyph == '.' && world.water[worldY][worldX] == 0 &&
          world.entities[worldY][worldX] == ' ' &&
          world.overlay[worldY][worldX] == ' ') {
        applyCloudLayer(renderer, cellRect, cloud);
        continue;
      }

      if (world.entities[worldY][worldX] == ' ' &&
          world.overlay[worldY][worldX] == ' ' &&
          world.water[worldY][worldX] == 0) {
        uint32_t hash=stableCellVisualHash(world,worldX,worldY);
        glyph = terrainGlyphVariant(glyph, hash, frame.season, world.weather);
      }

      SDL_Texture* texture = worldGlyphs.get(renderer, (unsigned char)glyph);
      if (texture) {
        RGB fg = fgForChar(world, glyph, frame.season, frame.seasonBlend,tick,
                           worldX,worldY,frame.seasonLight);
        applyDaylight(fg, daylight);

        if ((world.terrain[worldY][worldX] == ',' ||
             world.terrain[worldY][worldX] == '"') &&
            motion.strength>0.f) {
          float sway=grassSway01(motion,worldX,worldY);
          fg.g=clampU8(int(fg.g+9.f*sway));
          fg.r=clampU8(int(fg.r+3.f*sway));
        }

        if ((glyph == '/' || glyph == '\\' || glyph == '|') &&
            world.weather.state == STORM) {
          fg.r = clampU8(fg.r + 30);
          fg.g = clampU8(fg.g + 30);
          fg.b = clampU8(fg.b + 30);
        }

        SDL_SetTextureColorMod(texture, fg.r, fg.g, fg.b);
        SDL_RenderCopy(renderer, texture, nullptr, &cellRect);
      }

      applyCloudLayer(renderer, cellRect, cloud);
    }
  }
}

void renderHudBackground(SDL_Renderer* renderer, const Layout& layout) {
  SDL_Rect hud{0, layout.simHpx, layout.screenW, layout.hudH};
  setColor(renderer, 8, 8, 10);
  SDL_RenderFillRect(renderer, &hud);
}

}  // namespace

void render(SDL_Renderer* renderer, const Layout& layout, World& world,
            GlyphCache& worldGlyphs, GlyphCache& textGlyphs, int tick,
            bool showMenu, int menuPage, const std::vector<MidiParam>& params,
            int menuSel, bool synthEnabled, const std::string& sf2Path,
            UiLang uiLang) {
  RenderPassState frame;
  const auto season=seasonPositionAt(tick);
  frame.season=season.season;
  frame.seasonBlend=season.phase;
  frame.seasonLight=seasonLightFactor(season.season,season.phase);
  frame.viewW = std::max(1, W / std::max(1, g_zoom));
  frame.viewH = std::max(1, H / std::max(1, g_zoom));

  setColor(renderer, 0, 0, 0);
  SDL_RenderClear(renderer);

  updateModPool(world, tick, frame.viewW, frame.viewH);
  applyModMatrix();

  // The world pass costs ~2 SDL calls per cell (~45k/frame). The world only
  // visually changes on sim ticks, camera moves, or while ripples animate —
  // so render it into a cached target texture and blit that on quiet frames.
  static SDL_Texture* worldCache = nullptr;
  static int cacheW = -1, cacheH = -1;
  static int lastTick = -1, lastCamX = -1, lastCamY = -1, lastZoom = -1;
  static uint32_t lastSeed=0;
  static bool lastHadRipples=false;

  const bool canTarget = SDL_RenderTargetSupported(renderer) == SDL_TRUE;
  if (canTarget) {
    if (!worldCache || cacheW != layout.screenW || cacheH != layout.simHpx) {
      if (worldCache) SDL_DestroyTexture(worldCache);
      worldCache =
          SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                            SDL_TEXTUREACCESS_TARGET, layout.screenW,
                            std::max(1, layout.simHpx));
      cacheW = layout.screenW;
      cacheH = layout.simHpx;
      lastTick = -1;
    }
  }

  if (canTarget && worldCache) {
    const bool hasRipples = !g_ripples.empty();
    // The last cached ripple frame is no longer valid once the ripple expires,
    // even if the simulation is paused on the same tick.
    const bool dirty = tick != lastTick || world.worldSeed != lastSeed || g_camX != lastCamX ||
                       g_camY != lastCamY || g_zoom != lastZoom ||
                       hasRipples || lastHadRipples;
    if (dirty) {
      SDL_SetRenderTarget(renderer, worldCache);
      setColor(renderer, 0, 0, 0);
      SDL_RenderClear(renderer);
      renderWorldPass(renderer, layout, world, worldGlyphs, tick, frame);
      SDL_SetRenderTarget(renderer, nullptr);
      lastTick = tick;
      lastSeed = world.worldSeed;
      lastCamX = g_camX;
      lastCamY = g_camY;
      lastZoom = g_zoom;
      lastHadRipples = hasRipples;
    }
    SDL_Rect dst{0, 0, layout.screenW, layout.simHpx};
    SDL_RenderCopy(renderer, worldCache, nullptr, &dst);
  } else {
    renderWorldPass(renderer, layout, world, worldGlyphs, tick, frame);
  }

  if (layout.hudH > 0) renderHudBackground(renderer, layout);
  if (showMenu) {
    renderMenuOverlay(renderer, layout, world, textGlyphs, menuPage, params,
                      menuSel, synthEnabled, sf2Path, uiLang, frame.season);
  }

  SDL_RenderPresent(renderer);
}
